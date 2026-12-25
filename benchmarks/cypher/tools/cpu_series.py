import bisect


def point(rows, ts):
    times = [float(r["ts"]) for r in rows]
    i = bisect.bisect_right(times, ts)
    if not i:
        return rows[0]
    if i == len(times):
        return rows[-1]
    z = (ts - times[i - 1]) / (times[i] - times[i - 1])
    return {
        k: float(rows[i - 1][k] or 0) * (1 - z) + float(rows[i][k] or 0) * z
        for k in rows[i]
    }
