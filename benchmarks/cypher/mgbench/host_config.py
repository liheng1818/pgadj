"""Validate the shared server and client CPU sets before starting either DB."""
import os
import re


def cpu_list(spec):
    ids=set()
    for part in spec.split(','):
        if not re.fullmatch(r'[0-9]+(-[0-9]+)?',part):
            raise ValueError(f'Expected comma-separated CPU IDs or ranges, got {spec!r}')
        bounds=part.split('-')
        start,end=int(bounds[0]),int(bounds[-1])
        if end<start or end>1048575:
            raise ValueError(f'Invalid CPU range {part}')
        ids.update(range(start,end+1))
    return sorted(ids)


def validate_cpus(servers,clients,allowed):
    db=set(cpu_list(servers))
    load=set(cpu_list(clients))
    if db & load:
        raise ValueError('Client CPUs overlap database CPUs')
    if (db|load)-allowed:
        raise ValueError(f'CPUs not in this process affinity mask: {sorted((db|load)-allowed)[:16]}')
    return len(db)


if __name__=='__main__':
    print(validate_cpus(os.environ['DB_CPUS'],os.environ['CLIENT_CPUS'],os.sched_getaffinity(0)))
