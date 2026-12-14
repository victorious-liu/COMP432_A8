-- Q11: orders that shipped something by truck and something by rail
SELECT
        c.c_name,
        n.n_name,
        SUM (1)
FROM
        orders AS o
        JOIN lineitem AS l1 ON o.o_orderkey = l1.l_orderkey
        JOIN lineitem AS l2 ON o.o_orderkey = l2.l_orderkey
        JOIN customer AS c ON c.c_custkey = o.o_custkey
        JOIN nation AS n ON n.n_nationkey = c.c_nationkey
WHERE
        (o.o_orderstatus = "F")
        AND (l1.l_shipmode = "TRUCK")
        AND (l2.l_shipmode = "RAIL")
GROUP BY
        n.n_name, c.c_name;
