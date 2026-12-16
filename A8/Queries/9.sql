-- Q9: lineitem joined with itself (suppliers who were late on orders that someone else returned)
SELECT
        "name: " + s.s_name,
        n.n_name,
        SUM (1)
FROM
        supplier AS s
        JOIN lineitem AS l1 ON s.s_suppkey = l1.l_suppkey
        JOIN orders AS o ON o.o_orderkey = l1.l_orderkey
        JOIN lineitem AS l2 ON l2.l_orderkey = l1.l_orderkey
        JOIN nation AS n ON s.s_nationkey = n.n_nationkey
WHERE
        (l2.l_shipinstruct = "TAKE BACK RETURN")
        AND (o.o_orderstatus = "F")
        AND (l1.l_receiptdate > l1.l_commitdate)
        AND (o.o_orderpriority < "2-HIGH" OR o.o_orderpriority = "2-HIGH")
        AND (NOT l2.l_suppkey = l1.l_suppkey)
GROUP BY
        s.s_name, n.n_name;
