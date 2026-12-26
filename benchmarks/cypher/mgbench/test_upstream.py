"""Offline checks against the real upstream registry and parameter generators."""
import contextlib
import io
import unittest
import gzip
import itertools
import hashlib
from unittest.mock import Mock,patch
from pathlib import Path
from tempfile import TemporaryDirectory
from collections import Counter

from catalog import cases,generate,generator,parse,schedule
from host_config import validate_cpus
from data_cache import download,prepare_data
from calibration import calibrate
from engines import Engine,columns,signature,temporal
from upstream_suite import stats,run_window
from import_data import ldbc_graph,pokec_graph


class UpstreamTests(unittest.TestCase):
    def test_every_template(self):
        config=parse(['*'])
        all_cases=cases(['*'])
        self.assertEqual(len(all_cases),168)
        self.assertEqual(len(set(c.suite for c in all_cases)),16)
        self.assertEqual(len(set(c.path for c in all_cases)),168)
        objects={}
        for c in all_cases:
            if c.suite not in objects:
                objects[c.suite]=generator(c,config)
            q,p=generate(objects[c.suite],c)
            self.assertTrue(q)
            self.assertIsInstance(p,dict)
            if c.suite.startswith('ldbc'):
                q,p=temporal(q,p)
                self.assertNotIn('duration({',q)
            if not q.startswith('CALL '):
                self.assertTrue(columns(q))

    def test_variants(self):
        all_variants=cases(['*/*'])
        self.assertEqual(len(all_variants),492)
        config=parse(['*'])
        for key,group in itertools.groupby(all_variants,lambda c:(c.suite,c.variant)):
            group=list(group)
            obj=generator(group[0],config)
            for case in group:
                self.assertTrue(generate(obj,case)[0])

    def test_interactive_input(self):
        with TemporaryDirectory() as temp:
            path=Path(temp)
            (path/'person_0_0.csv').write_text('id|firstName|creationDate\n101|A|2020-01-01T00:00:00.000+0000\n102|B|2020-01-02T00:00:00.000+0000\n')
            (path/'person_knows_person_0_0.csv').write_text('Person.id|Person.id|creationDate\n102|101|2020-01-03T00:00:00+0000\n')
            v,e=ldbc_graph(path,False)
            self.assertEqual([p['id'] for _,p in v],[101,102])
            self.assertEqual(list(e),[(2,1,'KNOWS',{'creationDate':'2020-01-03T00:00:00'})])

    def test_bi_input(self):
        with TemporaryDirectory() as temp:
            root=Path(temp)/'initial_snapshot/dynamic'
            for key,data in [('Person','id|firstName\n3|A\n9|B\n'),
                             ('Person_knows_Person','creationDate|Person1Id|Person2Id\n2020-01-01T00:00:00Z|3|9\n')]:
                (root/key).mkdir(parents=True)
                with gzip.open(root/key/'part-01.csv.gz','wt') as f:
                    f.write(data)
            v,e=ldbc_graph(root,True)
            self.assertEqual([p['id'] for _,p in v],[3,9])
            self.assertEqual(list(e),[(1,2,'KNOWS',{'creationDate':'2020-01-01T00:00:00'})])

    def test_pokec_input(self):
        with TemporaryDirectory() as temp:
            path=Path(temp)/'small_import.cypher'
            path.write_text("CREATE (:User {id:2,age:30});\nCREATE (:User {id:1,age:22});\n"
                            "MATCH (a:User {id:1}), (b:User {id:2}) CREATE (a)-[:Friend]->(b);\n")
            v,e=pokec_graph(path)
            self.assertEqual([p['age'] for _,p in v],[22,30])
            self.assertEqual(list(e),[(1,2,'Friend',{})])
            path.write_text('DROP TABLE v;\n')
            with self.assertRaises(ValueError):
                list(pokec_graph(path)[0])

    def test_cpu_placement(self):
        allowed=set(range(128))
        self.assertEqual(validate_cpus('0-47,64-111','48-63,112-127',allowed),96)
        for db,load in [('2-3','3-4'),('1-128','0'),('2-0','5'),('0','')]:
            with self.assertRaises(ValueError):
                validate_cpus(db,load,allowed)

    def test_dataset_cache(self):
        with TemporaryDirectory() as temp:
            url='https://example.invalid/small'
            path=Path(temp)/'small'
            content=b'complete'
            expected=hashlib.sha256(content).hexdigest()
            data=io.BytesIO(content)
            data.headers={'Content-Length':str(len(content))}
            data.geturl=lambda:url
            with patch('data_cache.urllib.request.urlopen',return_value=data) as fetch:
                self.assertFalse(download(url,path,False,expected)['cache_hit'])
                self.assertTrue(download(url,path,True,expected)['cache_hit'])
                path.write_bytes(b'corrupt')
                with self.assertRaises(ValueError):
                    download(url,path,True,expected)
                fetch.assert_called_once()
            with self.assertRaises(FileNotFoundError):
                prepare_data(parse(['pokec/small','--fixture','upstream','--offline','--cache-directory',temp]))

    def test_pokec_registry(self):
        for variant in ('small','medium','large'):
            with TemporaryDirectory() as temp,patch('data_cache.download',return_value={}) as fetch:
                cfg=parse(['pokec/'+variant,'pokec_traversals/'+variant,'--fixture','upstream',
                           '--cache-directory',temp])
                self.assertEqual(prepare_data(cfg),[{}])
                url,path,offline,pin=fetch.call_args.args
                name='pokec_large.setup.cypher.gz' if variant=='large' else 'pokec_'+variant+'_import.cypher'
                self.assertTrue(url.endswith('/'+name))
                self.assertEqual(path.name,name)
                self.assertEqual(path.parent,Path(temp).resolve()/'datasets/pokec'/variant)
                self.assertEqual(bool(pin),variant=='small')
                self.assertFalse(offline)

    def test_measure_drains_without_signature(self):
        c=cases(['demo'])[0]
        client=Mock(cfg={'max_retries':0})
        values=iter([(1,),(2,)])
        client.fetch.return_value=values
        with patch('engines.signature',side_effect=AssertionError):
            self.assertEqual(Engine.execute(client,(c,'query',{}),validate=False),(None,0))
        self.assertEqual(list(values),[])

    def test_validate_excludes_meter_and_latency(self):
        client=Mock()
        client.execute.return_value=((1,'digest'),0)
        record={}
        with patch('upstream_suite.Meter',side_effect=AssertionError):
            result=run_window([client],['request']*3,parse(['demo']),record,validate=True)
        self.assertEqual(result,[(1,'digest')]*3)
        self.assertEqual(record['rows'],3)
        self.assertNotIn('qps',record)
        self.assertNotIn('latency_ms',record)

    def test_upstream_calibration_and_cache(self):
        with TemporaryDirectory() as temp:
            cfg=parse(['demo','--cache-directory',temp,'--single-threaded-runtime-sec','1'])
            c=cases(['demo/default/test/get_node_by_id'])[0]
            client=Mock(vendor='pgadj')
            def probe():
                return calibrate(client,generator(c,cfg),c,cfg,'test')
            with patch('calibration.time.perf_counter',side_effect=[0,.001,0,.002,0,.02]):
                first=probe()
            self.assertEqual([r['count'] for r in first['rounds']],[1,1,10])
            self.assertEqual(first['count'],500)
            client.execute.reset_mock()
            second=probe()
            self.assertTrue(second['cache_hit'])
            self.assertEqual(second['count'],first['count'])
            client.execute.assert_not_called()

    def test_date_and_number_comparison(self):
        q,p=temporal('DateTime($date) + duration({days: 100})',{'date':'2020-01-01'})
        self.assertEqual(p[q[1:]],'2020-04-10T00:00:00')
        case=cases(['ldbc_bi'])[0]
        self.assertEqual(signature([(1,2.0)],case),signature([(1,2)],case))
        self.assertNotEqual(signature([(1,2)],case),signature([(1,3)],case))

    def test_select(self):
        self.assertEqual(len(cases(['pokec_traversals'])),20)
        self.assertEqual(len(cases(['pokec_traversals/*/traversals/expansion_1_analytical'])),3)
        self.assertEqual(len(cases(['demo','demo'])),2)
        with self.assertRaises(ValueError):
            cases(['unknown'])

    def test_mix(self):
        cfg=parse('pokec --threads 1,4 --workload-realistic 200 20 50 10 20'.split())
        all_cases=cases(['pokec'])
        run=schedule(all_cases,None,cfg,200,101)
        self.assertEqual(run,schedule(all_cases,None,cfg,200,101))
        self.assertEqual(len(Counter(c.kind for c in run)),4)
        cfg=parse('demo --workload-mixed 2 0 0 0 0 100'.split())
        self.assertEqual(schedule(all_cases,all_cases[0],cfg,2,7),[all_cases[0]]*2)

    def test_invalid(self):
        for args in ('demo --threads 1,1','demo --count 1 --threads 4','pokec --phase validate --duration 2',
                     'demo --workload-realistic 1 90 0 0 10','demo --duration nan','demo --workload-mixed 2 1 1 1 1 1'):
            with self.assertRaises(SystemExit),contextlib.redirect_stderr(io.StringIO()):
                parse(args.split())

    def test_signature(self):
        c=cases(['demo'])[0]
        self.assertEqual(signature([(1,),(2,)],c),signature([(2,),(1,)],c))
        self.assertNotEqual(signature([(1,),(1,)],c),signature([(1,)],c))
        self.assertEqual(stats(range(1,101))['p99'],99)


if __name__=='__main__':
    unittest.main()
