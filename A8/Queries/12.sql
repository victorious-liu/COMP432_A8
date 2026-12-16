-- Q12: everyone who bought a part that one particular customer bought
SELECT
        c2.c_name,
        p.p_name,
        SUM (1)
FROM
        customer AS c1
        JOIN orders AS o1 ON o1.o_custkey = c1.c_custkey
        JOIN lineitem AS l1 ON o1.o_orderkey = l1.l_orderkey
        JOIN lineitem AS l2 ON l1.l_partkey = l2.l_partkey
        JOIN part AS p ON p.p_partkey = l2.l_partkey
        JOIN orders AS o2 ON o2.o_orderkey = l2.l_orderkey
        JOIN customer AS c2 ON o2.o_custkey = c2.c_custkey
WHERE
        (c1.c_name = "Customer#000129200")
GROUP BY
        c2.c_name,
        p.p_name;
