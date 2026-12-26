"""Produce the upstream compare_results.py schema for each paired window."""
import json
from pathlib import Path
import platform
import subprocess
import sys


def export(report):
    if report['status']!='passed':
        raise ValueError('Cannot export unverified windows')
    cfg=report['plan']
    for workers in cfg['threads']:
        for repeat in range(1,cfg['repeat']+1):
            files=[]
            stem=f'{cfg["fixture"]}-{workers}w-{repeat}'
            for vendor in ('neo4j','pgadj'):
                result={'__run_configuration__':dict(vendor=vendor,condition=cfg['warm_up'],
                         num_workers_for_benchmark=workers,single_threaded_runtime_sec=cfg['calibrate'],
                         platform=platform.platform())}
                for name,data in report['datasets'].items():
                    suite,variant=name.split('/')
                    result.setdefault(suite,{})[variant]={}
                for run in report['runs']:
                    if run['workers']!=workers or run['repeat']!=repeat:
                        continue
                    path=run['path'].split('/')
                    if len(path)==3:
                        path.append('realistic')
                    suite,variant,group,query=path
                    metrics=run[vendor]
                    summary=dict(count=metrics['completed'],duration=metrics['seconds'],num_workers=workers,
                                 throughput=metrics['qps'],retries=metrics['retries'],database={},
                                 latency_stats={k:v/1000 for k,v in metrics['latency_ms'].items()})
                    if metrics['resources']['available']:
                        summary['database']['memory']=metrics['resources']['rss_peak_sampled']
                    result[suite][variant].setdefault(group,{})[query]={'without_fine_grained_authorization':summary}
                file=f'{vendor}-{stem}.json'
                Path(file).write_text(json.dumps(result,indent=2)+'\n')
                files.append(file)
            subprocess.run([sys.executable,str(Path(__file__).parent/'native/compare_results.py'),
                           '--different-vendors','--compare',*files,'--output',stem+'.html'],check=True)
