import datetime
import json
from pathlib import Path

import duckdb

D = duckdb.connect()
D.execute("SET threads=1")
out = {}


def rows(p, n=1):
    x = D.execute(f"SELECT * FROM 'work/{p}.parquet' LIMIT {n}")
    keys = [c[0][0].lower() + c[0][1:] for c in x.description]
    for r in x.fetchall():
        yield dict(zip(keys, r))


for n in "1 2 3a 3b 4 5 6 7 8 9 10 11 12 13a 13b".split():
    a = []
    for p in rows("driver/parameters/interactive-" + n, 5):
        for k in ["useFrom", "useUntil"]:
            p.pop(k, None)
        if "durationDays" in p:
            p["endDate"] = p["startDate"] + datetime.timedelta(
                days=p.pop("durationDays")
            )
        a.append(
            {
                k: int(v.replace(tzinfo=datetime.timezone.utc).timestamp() * 1000)
                if hasattr(v, "timestamp")
                else v
                for k, v in p.items()
            }
        )
    out["IC" + n] = a
for n in range(1, 8):
    k = "messageId" if n >= 4 else "personId"
    out["IS" + str(n)] = list(rows("driver/parameters/interactive-" + k, 10))
for j, t in enumerate(
    "Person Person_likes_Post Person_likes_Comment Forum Forum_hasMember_Person Post Comment Person_knows_Person".split(),
    1,
):
    for sub in ("deletes", "inserts"):
        d = next(rows(f"streams/{sub}/{t}"))
        if "id" in d:
            d[t.lower() + "Id"] = d.pop("id")
        for k, v in dict(
            creatorPersonId="authorPersonId",
            locationCountryId="countryId",
            containerForumId="forumId",
            locationCityId="cityId",
            title="forumTitle",
            firstName="personFirstName",
            lastName="personLastName",
            parentPostId="replyToPostId",
            parentCommentId="replyToCommentId",
            email="emails",
        ).items():
            if k in d:
                d[v] = d.pop(k)
        if j == 1 and sub == "inserts":
            d["languages"] = d.pop("language")
        for k, v in d.items():
            if v is None:
                d[k] = (
                    0
                    if k.startswith("replyTo")
                    else ([] if k in ["tagIds", "workAt", "studyAt"] else "")
                )
        for key in ["languages", "emails", "studyAt", "workAt", "tagIds"]:
            if key in d:

                def conv(s):
                    return (
                        int(s)
                        if key == "tagIds"
                        else list(map(int, s.split(",")))
                        if key in ["studyAt", "workAt"]
                        else s
                    )

                d[key] = [conv(s) for s in d[key].split(";") if s] if d[key] else []
        out[("INS" if sub == "inserts" else "DEL") + str(j)] = [d]
Path("raw/params.json").write_text(json.dumps(out, ensure_ascii=False, indent=1))
print(out["INS1"], out["INS7"])
