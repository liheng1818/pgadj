"""Export one sorted label at a time, then map edges without a giant table join."""

import gzip
import json
import os
import shutil
import subprocess
from pathlib import Path

import duckdb

labs = "Person Post Comment Forum Place Organisation Tag TagClass".split()
fields = "id creationDate birthday length imageFile locationIP browserUsed language content firstName lastName gender speaks email title name url".split()


def vf(a, k):
    if k == "speaks" and a == "Person":
        return "language"
    if k == "language" and a == "Person":
        return "NULL"
    if k == "creationDate":
        return "epoch_ms(creationDate::timestamptz)"
    if k == "birthday":
        return "epoch_ms(birthday::date)"
    if k in ("id", "length"):
        return k + "::bigint"
    return '"' + k + '"'


E = [
    ("Person_knows_Person", 1, 1, "Person1Id", 1, "Person2Id", "creationDate"),
    ("Post", 2, 2, "id", 1, "CreatorPersonId", None),
    ("Comment", 2, 3, "id", 1, "CreatorPersonId", None),
    ("Comment", 3, 3, "id", 2, "ParentPostId", None),
    ("Comment", 3, 3, "id", 3, "ParentCommentId", None),
    ("Comment", 4, 3, "id", 5, "LocationCountryId", None),
    ("Post", 4, 2, "id", 5, "LocationCountryId", None),
    ("Person", 4, 1, "id", 5, "LocationCityId", None),
    ("Post", 5, 4, "ContainerForumId", 2, "id", None),
    ("Forum", 6, 4, "id", 1, "ModeratorPersonId", None),
    ("Forum_hasMember_Person", 7, 4, "ForumId", 1, "PersonId", "creationDate"),
    ("Person_likes_Post", 8, 1, "PersonId", 2, "PostId", "creationDate"),
    ("Person_likes_Comment", 8, 1, "PersonId", 3, "CommentId", "creationDate"),
    ("Forum_hasTag_Tag", 9, 4, "ForumId", 7, "TagId", None),
    ("Comment_hasTag_Tag", 9, 3, "CommentId", 7, "TagId", None),
    ("Post_hasTag_Tag", 9, 2, "PostId", 7, "TagId", None),
    ("Person_hasInterest_Tag", 10, 1, "personId", 7, "interestId", None),
    ("Person_studyAt_University", 11, 1, "PersonId", 6, "UniversityId", "classYear"),
    ("Person_workAt_Company", 12, 1, "PersonId", 6, "CompanyId", "workFrom"),
    ("Place", 13, 5, "id", 5, "PartOfPlaceId", None),
    ("Organisation", 14, 6, "id", 5, "LocationPlaceId", None),
    ("Tag", 15, 7, "id", 8, "TypeTagClassId", None),
    ("TagClass", 16, 8, "id", 8, "SubclassOfTagClassId", None),
]


def vertices(root, dest):
    db = duckdb.connect()
    db.execute("SET threads=2;SET timezone='UTC';SET preserve_insertion_order=false")
    db.execute("set memory_limit=?", [os.getenv("CONVERT_MEMORY", "2300MB")])
    db.execute("set temp_directory='work/sf/tmp'")
    counts = {}
    offset = 0
    with open(dest / "v.csv", "xb") as output:
        for lid, a in enumerate(labs, 1):
            path = next(root.glob("*/" + a))
            dat = str(path / "*.gz").replace("'", "''")
            db.execute(f"""CREATE OR REPLACE VIEW src AS SELECT * FROM read_csv('{dat}',
      header=true, all_varchar=true, delim='|', quote='', escape='', parallel=false)""")
            cols = [z[0].lower() for z in db.execute("describe src").fetchall()]
            lab = "'" + (a + ";Message" if a in ["Post", "Comment"] else a) + "'"
            if a in ["Place", "Organisation"]:
                lab += "||';'||type"
            proj = ",".join(
                (
                    vf(a, k)
                    if (k.lower() in cols or (k == "speaks" and a == "Person"))
                    else "NULL"
                )
                + ' as "'
                + k
                + '"'
                for k in fields
            )
            # Explicitly cast the raw textual ID before sorting. Preserve numeric order even with spill.
            n = db.execute(f"""COPY (SELECT {offset}+row_number() over(order by id::bigint) AS vid,
            {lab} AS labels,{lid} AS lid,{proj} FROM src ORDER BY vid)
         TO 'work/sf/label.csv' (HEADER false, DELIMITER '|')""").fetchone()[0]
            tmp = dest / "label.csv"
            with tmp.open("rb") as chunk:
                shutil.copyfileobj(chunk, output, 1024 * 1024)
            tmp.unlink()
            counts[a] = n
            offset += n
            print("vertices", a, n, flush=True)
    db.close()
    return counts


def config(root, dest):
    (dest / "v.header").write_text(
        ":ID|:LABEL|:IGNORE|id:long|creationDate:long|birthday:long|length:long|imageFile|locationIP|browserUsed|language|content|firstName|lastName|gender|speaks:string[]|email:string[]|title|name|url\n"
    )
    with open(dest / "edges.cfg", "w") as cfg:
        for name in dict.fromkeys(x[0] for x in E):
            paths = sorted(root.glob(f"*/{name}/*.gz"))
            if not paths:
                raise FileNotFoundError(name)
            for p in paths:
                with gzip.open(p, "rt") as f:
                    cols = f.readline().strip().lower().split("|")
                print(p, sum(x[0] == name for x in E), file=cfg)
                for j, (t, k, u, a, v, b, pr) in enumerate(E):
                    if t != name:
                        continue
                    print(
                        j,
                        k,
                        u,
                        cols.index(a.lower()),
                        v,
                        cols.index(b.lower()),
                        cols.index(pr.lower()) if pr else -1,
                        int(pr == "creationDate"),
                        file=cfg,
                    )
                    (dest / f"e{j}.header").write_text(
                        ":START_ID|:END_ID|:IGNORE|:TYPE|"
                        + (pr + ":long" if pr else ":IGNORE")
                        + "\n"
                    )


def main():
    root = Path("work/source/snapshot")
    dest = Path("work/sf")
    dest.mkdir(parents=True, exist_ok=True)
    config(root, dest)
    counts = vertices(root, dest)
    with open(dest / "edges.cfg") as cfg:
        subprocess.run([os.environ["EDGE_BIN"]], stdin=cfg, check=True)
    ecount = int((dest / "edges.count").read_text())
    data = dict(
        sf=int(os.environ["SF"]),
        labels=counts,
        vertices=sum(counts.values()),
        edges=ecount,
    )
    (dest / "counts.json").write_text(json.dumps(data, indent=2))
    print(data)


if __name__ == "__main__":
    main()
