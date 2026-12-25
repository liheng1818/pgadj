SELECT pg_temp.expect(count(*)=1 AND bool_and((cal='2024-02-29'::date AND wk='2024-01-01'::date
 AND local_ts='2024-02-29 14:15:16.123456'::timestamp AND frac=123456789
 AND utc='1969-12-31 23:59:59.999+00'::timestamptz) IS TRUE),'typed calendars and negative epoch')
FROM pgadj.cypher('demo',$$
  RETURN date({year:2024,ordinalDay:60}),date('2024-W01-1'),
         localdatetime('2024-02-29T14:15:16.123456'),
         datetime.fromepoch(0,123456789).nanosecond,datetime.fromepochmillis(-1)
$$) AS t(cal date, wk date, local_ts timestamp, frac bigint, utc timestamptz);
SELECT pg_temp.expect(count(*)=1 AND bool_and((d='PT5H' AND txt='星河' AND k=63 AND n=3) IS TRUE),'DST, unicode, octal and split')
FROM pgadj.cypher('demo',$$
  RETURN duration.inSeconds(datetime('2017-10-29T00:00[Europe/Stockholm]'),
                            localdatetime('2017-10-29T04:00')),
         substring('看星河',1,2),0o77,size(split('a,b,c',','))
$$) AS t(d text,txt text,k bigint,n int);
DO $test$
BEGIN
  BEGIN
    PERFORM * FROM pgadj.cypher('demo', $$RETURN date('2023-02-29')$$) AS t(d date);
    RAISE EXCEPTION 'accepted invalid leap day';
  EXCEPTION WHEN invalid_parameter_value THEN NULL; END;
  BEGIN
    PERFORM * FROM pgadj.cypher('demo', $$RETURN datetime('+294276-12-31T23:59-05:00')$$) AS t(ts timestamptz);
    RAISE EXCEPTION 'accepted out of range timestamp after offset';
  EXCEPTION WHEN invalid_parameter_value THEN NULL; END;
  BEGIN
    PERFORM * FROM pgadj.cypher('demo', $$RETURN $missing$$) AS t(n text);
    RAISE EXCEPTION 'accepted missing parameter';
  EXCEPTION WHEN invalid_parameter_value THEN NULL; END;
END $test$;
\echo PASS F calendar, typed timestamps, epoch, DST, Unicode, literals and negative cases
