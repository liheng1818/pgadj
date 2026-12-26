"""Resolve real upstream templates, including those specific to one engine.

Generation is deliberately separate from execution. A Cypher template compiled
by the upstream Neo4j/Memgraph generator still has to pass both databases.
"""
import argparse
from dataclasses import dataclass
from fnmatch import fnmatchcase
import json
import math
import os
from pathlib import Path
import random
import re
import sys
from unittest.mock import patch

import helpers
from benchmark_context import BenchmarkContext


@dataclass(frozen=True)
class Case:
    suite: str
    variant: str
    group: str
    query: str
    method: str

    @property
    def path(self):
        return '/'.join((self.suite,self.variant,self.group,self.query))

    @property
    def kind(self):
        if self.suite == 'load_parquet' or self.group == 'create' or any(
                s in self.query for s in ('insert_', 'delete_', 'vertex_write','edge_write')):
            return 'write'
        if self.group in ('update','rewrite') or 'update' in self.query or self.suite in (
                'supernode','high_write_set_property'):
            return 'update'
        if self.suite.startswith('ldbc') or self.group in ('aggregation','traversals') or any(
                s in self.query for s in ('aggregate','analytical','shortest','neighbours','expansion')):
            return 'analytical'
        return 'read'

    @property
    def dialect(self):
        if self.suite=='demo':
            return 'memgraph'
        if self.suite in ('demo','pokec','pokec_parallel_runtime','pokec_traversals',
                          'ldbc_interactive','ldbc_bi'):
            return 'neo4j'
        return 'memgraph'


REGISTRY = {k:v for k,v in helpers.get_available_workloads().items() if v[1]}


def cases(patterns):
    """Wildcards select the default variant unless a variant is specified."""
    selected = {}
    for spec in patterns:
        parts = spec.split('/')
        if not 1 <= len(parts) <= 4 or not all(parts):
            raise ValueError(f'Expected suite[/variant[/group[/query]]], got {spec}')
        suite, variant, group, name = (parts+['*']*3)[:4]
        found = False
        for key,(cls,groups) in sorted(REGISTRY.items()):
            if not fnmatchcase(key,suite):
                continue
            variants = cls.VARIANTS if len(parts)>1 else [cls.DEFAULT_VARIANT]
            for v in variants:
                if not fnmatchcase(v,variant):
                    continue
                for g,methods in groups.items():
                    for q,m in methods:
                        if fnmatchcase(g,group) and fnmatchcase(q,name):
                            c = Case(key,v,g,q,m)
                            selected[c.path] = c
                            found = True
        if not found:
            raise ValueError(f'No upstream queries match {spec!r}')
    return list(selected.values())


def catalog(patterns):
    return [dict(path=c.path,kind=c.kind,generator=c.dialect,
                 variants=REGISTRY[c.suite][0].VARIANTS) for c in cases(patterns)]


def weights(values):
    vals=[int(s) for s in values]
    if any(s<0 for s in vals) or sum(vals)!=100:
        raise ValueError('Workload weights must be nonnegative and sum to 100')
    return vals


def parse(argv):
    parser=argparse.ArgumentParser(description='Run upstream mgbench templates on fresh pgadj / Neo4j instances')
    parser.add_argument('patterns',nargs='+',metavar='suite[/variant[/group[/query]]')
    parser.add_argument('--fixture',choices=['sample','upstream'],default='sample')
    parser.add_argument('--data-dir',type=Path,help='Local dataset root for upstream imports')
    parser.add_argument('--cache-directory',type=Path,default=Path.home()/'.cache'/'pgadj-mgbench')
    parser.add_argument('--offline',action='store_true',help='Do not download missing inputs')
    parser.add_argument('--threads','--num-workers-for-benchmark',default='1')
    parser.add_argument('--num-workers-for-import',dest='import_workers',type=int,default=1)
    parser.add_argument('--repeat',type=int,default=1)
    parser.add_argument('--seed',type=int,default=2026)
    parser.add_argument('--warm-up',choices=['cold','hot','vulcanic'],default='cold')
    parser.add_argument('--warmup',type=int,help='explicit untimed request count per window')
    parser.add_argument('--max-retries',type=int,default=49,help='Transient retries after the first attempt')
    parser.add_argument('--timeout',type=int,default=30,help='query timeout in seconds')
    parser.add_argument('--report-interval',type=float,default=1.0)
    parser.add_argument('--database-workers',type=int,default=0,help='PostgreSQL max_parallel_workers_per_gather')
    parser.add_argument('--neo-parallel',action='store_true',help='request runtime=parallel on parallel suite')
    parser.add_argument('--native-filtered-path',action='store_true',help=argparse.SUPPRESS)
    parser.add_argument('--phase',choices=('both','validate','measure'),default='both')
    parser.add_argument('--isolation',choices=('graph','reload','restart'),default='graph')
    parser.add_argument('--query-count-lower-bound',type=int,default=30)
    parser.add_argument('--no-load-query-counts',action='store_true')
    parser.add_argument('--no-save-query-counts',action='store_true')
    parser.add_argument('--vector-index',action='store_true',help='Require pgvector HNSW and Neo4j vector indexes')
    parser.add_argument('--fail-fast',action='store_true')
    count=parser.add_mutually_exclusive_group()
    count.add_argument('--count',type=int,default=None)
    count.add_argument('--duration','--time-depended-execution',type=float)
    count.add_argument('--single-threaded-runtime-sec',dest='calibrate',type=float)
    mix=parser.add_mutually_exclusive_group()
    mix.add_argument('--workload-realistic',nargs=5,type=int,metavar=('N','WRITE','READ','UPDATE','ANALYTICAL'))
    mix.add_argument('--workload-mixed',nargs=6,type=int,metavar=('N','WRITE','READ','UPDATE','ANALYTICAL','FOCUS'))
    a=parser.parse_intermixed_args(argv)
    try:
        a.threads = [int(n) for n in a.threads.split(',')]
        a.connections = int(os.getenv('PG_MAX_CONNECTIONS','100'))
        if min(a.threads)<1 or max(a.threads)>a.connections-3 or a.connections>262143 or len(a.threads)!=len(set(a.threads)):
            raise ValueError('Distinct positive concurrency levels up to PG_MAX_CONNECTIONS - 3 are required')
        if not 1<=a.import_workers<=a.connections-4:
            raise ValueError('Import workers must fit the connection budget')
        if min(a.repeat,a.timeout,a.query_count_lower_bound)<1 or a.max_retries<0 or a.database_workers<0 or (a.warmup is not None and a.warmup<0):
            raise ValueError('Invalid repeat, timeout, warmup or database worker count')
        for val in (a.duration,a.calibrate,a.report_interval,a.count):
            if val is not None and (not math.isfinite(val) or val<=0):
                raise ValueError('Timing and count arguments must be positive and finite')
        if a.phase=='validate' and (a.duration or a.calibrate or a.warmup or a.warm_up!='cold'):
            raise ValueError('Validation uses fixed counts without performance warmup or calibration')
        if a.warmup is not None and a.warm_up!='cold':
            raise ValueError('Use either --warmup or --warm-up')
        mix=a.workload_realistic or a.workload_mixed
        if mix:
            weights(mix[1:])
            if a.count is not None or a.calibrate:
                raise ValueError('Mixed/realistic workload already specifies a count')
            a.count=mix[0]
        if a.count is None:
            a.count=max(256 if a.duration else 1,max(a.threads))
        if a.count<max(a.threads):
            raise ValueError('At least one query per client is required')
        a.cache_directory=str(a.cache_directory.expanduser().resolve())
        if a.data_dir and a.fixture!='upstream':
            raise ValueError('--data-dir requires --fixture upstream')
        if a.fixture=='upstream':
            a.data_dir=str((a.data_dir or Path(a.cache_directory)/'datasets').expanduser().resolve())
        chosen=cases(a.patterns)
        if mix:
            if len({(c.suite,c.variant) for c in chosen})!=1:
                raise ValueError('Mix within one workload and variant')
            for kind,ratio in zip(('write','read','update','analytical'),mix[1:]):
                if ratio and not any(c.kind==kind for c in chosen):
                    raise ValueError(f'No {kind} queries selected')
        return vars(a)
    except (OSError,ValueError) as exc:
        parser.error(str(exc))


def schedule(selected, focus, config, n, seed):
    mix=config['workload_realistic'] or config['workload_mixed']
    if not mix:
        return [focus]*n
    pools=[[c for c in selected if c.kind==kind] for kind in ('write','read','update','analytical')]
    if config['workload_mixed']:
        pools.append([focus])
    rng=random.Random(seed)
    return [rng.choice(pool) for pool in rng.choices(pools,weights=mix[1:],k=n)]


# Small parameter set for exercising the LDBC templates without network access.
SAMPLE_PARAMS=dict(personId=1,person1Id=1,person2Id=3,firstName='Bob',country='X',countryName='X',
                   country1='X',country2='Y',countryXName='X',countryYName='Y',durationDays=60,
                   tag='Graph',tagName='Graph',tagClass='Topic',tagClassName='Topic',workFromYear=2022,
                   lengthThreshold=100,languages=['en'],minDate='2010-01-01T00:00:00',
                   maxDate='2025-01-01T00:00:00',startDate='2020-01-01T00:00:00',date='2020-01-01',
                   endDate='2025-01-01T00:00:00',datetime='2025-01-01T00:00:00')


def directory(config, case):
    return Path(config['data_dir'] or '.')/case.suite/case.variant if not case.suite.startswith('pokec') else Path(config['data_dir'] or '.')/'pokec'/case.variant


def generator(case,config):
    cls=REGISTRY[case.suite][0]
    ctx=BenchmarkContext(vendor_name=case.dialect)
    if case.suite.startswith('ldbc'):
        # Avoid implicit downloads in the paired runner.
        params=directory(config,case)/'parameters'
        with patch.object(cls,'_prepare_parameters_directory',return_value=params):
            obj=cls(case.variant,ctx)
        if config['fixture']=='sample':
            obj._get_query_parameters=lambda: SAMPLE_PARAMS.copy()
        elif not params.is_dir():
            raise FileNotFoundError(params)
    else:
        obj=cls(case.variant,ctx)
    if config['fixture']=='sample':
        obj.sample=True
        if case.suite.startswith('pokec'):
            obj._num_vertices=64
        if case.suite.startswith(('text_search','vector_search')):
            obj._nodes_count=64
            obj._edges_count=128
            obj._next_node_id=64
            obj._next_edge_id=128
        if case.suite=='hub_edge_rewrite':
            obj._get_random_user=lambda:random.randint(1,32)
    return obj


def generate(obj,case):
    q,p=getattr(obj,case.method)()
    if case.suite=='demo' and 'id' in p and getattr(obj,'sample',False):
        p['id']%=32
    if case.suite.startswith('ldbc'):
        required=set(re.findall(r'\$(\w+)',q))
        if missing:=required-p.keys():
            raise ValueError(f'{case.path} missing substitution parameters {sorted(missing)}')
        p={key:p[key] for key in sorted(required)}
    return q.strip().rstrip(';'),p


if __name__=='__main__':
    print(json.dumps(catalog(sys.argv[1:] or ['*']),indent=2))
