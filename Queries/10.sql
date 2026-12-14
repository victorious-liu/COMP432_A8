-- Q10: two copies of nation and of region, and a disjunction that spans tables
SELECT
        "date was " + o.o_orderdate,
        SUM (1)
FROM
        orders AS o
        JOIN customer AS c ON o.o_custkey = c.c_custkey
        JOIN nation AS n1 ON c.c_nationkey = n1.n_nationkey
        JOIN region AS r1 ON n1.n_regionkey = r1.r_regionkey
        JOIN nation AS n2 ON c.c_nationkey = n2.n_nationkey OR n1.n_regionkey = n2.n_regionkey
        JOIN region AS r2 ON n2.n_regionkey = r2.r_regionkey
WHERE
        (r1.r_name = "AMERICA")
        AND (r2.r_name = "AMERICA" OR r2.r_name = "MIDDLE EAST")
        AND (o.o_orderstatus = "F")
        AND (o.o_orderpriority < "2-HIGH" OR o.o_orderpriority = "2-HIGH")
        AND (o.o_orderdate > "1995-01-01" OR o.o_orderdate = "1995-01-01")
        AND (o.o_orderdate < "1996-12-31" OR o.o_orderdate = "1996-12-31")
GROUP BY
        o.o_orderdate;
