"""Offline adapters for extracted LDBC SNB partitions and Pokec import dumps."""
import ast
import csv
from datetime import datetime,timezone
import gzip
import json
from contextlib import closing
import re
import sqlite3

from workloads.importers.importer_ldbc_interactive import HEADERS_INTERACTIVE


def open_text(path):
    return (gzip.open if path.suffix=='.gz' else open)(path,'rt',encoding='utf-8-sig',newline='')


def typed(name,value):
    if name in ('id','length','classYear','workFrom','age'):
        return int(value)
    if name in ('creationDate','joinDate','deletionDate'):
        d=datetime.fromisoformat(value.replace('Z','+00:00'))
        if d.tzinfo:
            d=d.astimezone(timezone.utc).replace(tzinfo=None)
        return d.isoformat()
    return value


def ldbc_graph(root,bi):
    """Stream node files first. A temporary SQLite map resolves typed business IDs."""
    nodes=[]
    links=[]
    names={k.split('/')[1].lower():h for k,h in HEADERS_INTERACTIVE.items()}
    for file in sorted(root.rglob('*')):
        if not file.is_file() or not file.name.endswith(('.csv','.csv.gz','.gz')) or '_neo.' in file.name:
            continue
        if bi:
            if 'initial_snapshot' not in file.parts:
                continue
            key=file.parent.name
        else:
            key=re.sub(r'_\d+_\d+\.csv(?:\.gz)?$','',file.name)
            if key.lower() not in names:
                continue
        parts=key.split('_')
        if len(parts)==1:
            if key.lower() in names:
                nodes.append((file,key))
        elif len(parts)==3:
            links.append((file,parts))
    if not nodes or not links:
        raise ValueError(f'No LDBC snapshot at {root}')
    # Empty filename creates a private temporary database deleted on close.
    ids=sqlite3.connect('')
    ids.execute('CREATE TABLE mapping(label TEXT,id INTEGER,vid INTEGER,PRIMARY KEY(label,id)) WITHOUT ROWID')

    def partitions(file):
        with open_text(file) as f:
            reader=csv.reader(f,delimiter='|')
            header=next(reader)
            for row in reader:
                if row:
                    yield dict(zip(header,row,strict=True))

    def domain(label):
        key=label.lower()
        if key in ('city','country','continent'):
            return 'place'
        if key in ('company','university'):
            return 'organisation'
        return key

    def vertices():
        vid=0
        for file,key in nodes:
            label=re.search(r'ID\((\w+)\)',names[key.lower()])[1]
            for values in partitions(file):
                vid+=1
                attrs={k:typed(k,v) for k,v in values.items() if v and k!='type'}
                labels=[label]
                if label in ('Post','Comment'):
                    labels.append('Message')
                if values.get('type'):
                    labels.append(values['type'].capitalize())
                ids.execute('INSERT INTO mapping VALUES (?,?,?)',(domain(label),attrs['id'],vid))
                yield labels,attrs

    def lookup(key,value):
        row=ids.execute('SELECT vid FROM mapping WHERE label=? AND id=?',(domain(key),int(value))).fetchone()
        if not row:
            raise ValueError(f'Unknown endpoint {key}/{value}')
        return row[0]

    def edges():
        try:
            for file,(a,rel,b) in links:
                kind=re.sub(r'(?<!^)(?=[A-Z])','_',rel).upper()
                with open_text(file) as f:
                    reader=csv.reader(f,delimiter='|')
                    header=next(reader)
                    # Preserve the two identical Person.id columns in KNOWS.
                    index=[i for i,k in enumerate(header) if k.lower().endswith('id') or k.lower().endswith('.id')]
                    if len(index)!=2:
                        raise ValueError(f'Expected two endpoint IDs in {file}: {header}')
                    left,right=index
                    for row in reader:
                        if not row:
                            continue
                        props={k:typed(k,v) for i,(k,v) in enumerate(zip(header,row,strict=True)) if v and i not in index}
                        yield lookup(a,row[left]),lookup(b,row[right]),kind,props
        finally:
            ids.close()
    return vertices(),edges()


def pokec_graph(file):
    """Read the single-statement text dump without executing input as SQL/Cypher."""
    def statements():
        with open_text(file) as src:
            for i,line in enumerate(src,1):
                line=line.strip().rstrip(';')
                if not line or line.startswith('//'):
                    continue
                yield i,line
    def nodes():
        for i,line in statements():
            if line.upper().startswith('MATCH'):
                continue
            match=re.fullmatch(r'CREATE\s*\(\s*\w*\s*:\s*User\s*(\{.*\})\s*\)',line,re.I)
            if not match:
                raise ValueError(f'Unrecognized Pokec node at {file}:{i}')
            literal=re.sub(r'([{,]\s*)`?(\w+)`?\s*:',r"\1'\2':",match[1])
            literal=re.sub(r'(:\s*)(null|true|false)(?=\s*[,}])',
                           lambda m:m[1]+{'null':'None','true':'True','false':'False'}[m[2]],literal)
            props=ast.literal_eval(literal)
            yield ['User'],{k:v for k,v in props.items() if v is not None}
    def vertices():
        # The official dump is shuffled. Keep physical VID equal to User.id,
        # including for BFS, without retaining large graphs in Python memory.
        with closing(sqlite3.connect('')) as db:
            db.execute('CREATE TABLE users(id INTEGER PRIMARY KEY,attrs TEXT)')
            for _,props in nodes():
                if type(props.get('id')) is not int:
                    raise ValueError('Pokec requires an integer id')
                db.execute('INSERT INTO users VALUES (?,?)',(props['id'],json.dumps(props)))
            for vid,(key,attrs) in enumerate(db.execute('SELECT id,attrs FROM users ORDER BY id'),1):
                if key!=vid:
                    raise ValueError(f'Expected dense Pokec IDs, got {key} at {vid}')
                yield ['User'],json.loads(attrs)
    def edges():
        for i,line in statements():
            if not line.upper().startswith('MATCH'):
                continue
            node_ids=re.findall(r'\b(?:\w+\.)?id\s*[:=]\s*(\d+)',line,re.I)
            endpoint=re.search(r'CREATE\s*\((\w+)\)\s*-\[\w*\s*:\s*Friend\]\s*->\s*\((\w+)\)',line,re.I)
            bindings=re.findall(r'\((\w+)\s*:\s*User\b',line,re.I)
            if len(node_ids)!=2 or len(bindings)!=2 or not endpoint:
                raise ValueError(f'Unrecognized Pokec edge at {file}:{i}')
            table=dict(zip(bindings,map(int,node_ids)))
            yield table[endpoint[1]],table[endpoint[2]],'Friend',{}
    return vertices(),edges()
