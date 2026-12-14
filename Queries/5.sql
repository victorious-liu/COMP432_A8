-- Q5: lots of aggregates over a range of ship dates
SELECT
        "return flag was " + l.l_returnflag,
        SUM (l.l_quantity),
        SUM (l.l_extendedprice),
        SUM (l.l_extendedprice * (1 - l.l_discount)),
        SUM (l.l_extendedprice * (1 - l.l_discount) * (1 + l.l_tax)),
        AVG (l.l_quantity),
        AVG (l.l_extendedprice),
        AVG (l.l_discount),
        SUM (1)
FROM
        lineitem AS l
WHERE
        (l.l_shipdate < "1998-12-01") AND
        (l.l_shipdate > "1998-06-01")
GROUP BY
        l.l_returnflag;
