-- Q7: a five-way join, with a large result
SELECT
        ps.ps_partkey,
        AVG (ps.ps_supplycost)
FROM
        part AS p
        JOIN partsupp AS ps ON p.p_partkey = ps.ps_partkey
        JOIN supplier AS s ON s.s_suppkey = ps.ps_suppkey
        JOIN nation AS n ON s.s_nationkey = n.n_nationkey
        JOIN region AS r ON n.n_regionkey = r.r_regionkey
WHERE
        (r.r_name = "AMERICA")
GROUP BY
        ps.ps_partkey;
