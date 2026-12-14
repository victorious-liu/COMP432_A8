-- Q8: a six-way join
SELECT
        n.n_name,
        o.o_orderdate,
        l.l_extendedprice * (1 - l.l_discount) - ps.ps_supplycost * l.l_quantity
FROM
        lineitem AS l
        JOIN supplier AS s ON s.s_suppkey = l.l_suppkey
        JOIN partsupp AS ps ON ps.ps_suppkey = l.l_suppkey AND ps.ps_partkey = l.l_partkey
        JOIN part AS p ON p.p_partkey = l.l_partkey
        JOIN orders AS o ON o.o_orderkey = l.l_orderkey
        JOIN nation AS n ON s.s_nationkey = n.n_nationkey
WHERE
        (l.l_shipmode = "TRUCK" OR l.l_shipmode = "RAIL")
        AND (l.l_shipdate < "1998-12-01")
        AND (l.l_shipdate > "1998-06-01")
        AND (p.p_type = "STANDARD POLISHED TIN" OR
             p.p_type = "ECONOMY BRUSHED TIN" OR
             p.p_type = "ECONOMY POLISHED NICKEL" OR
             p.p_type = "SMALL ANODIZED COPPER");
