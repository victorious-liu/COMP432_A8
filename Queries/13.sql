-- Q13: the orders placed on one particular day
SELECT
        o.o_orderkey,
        o.o_totalprice,
        c.c_name
FROM
        orders AS o JOIN customer AS c ON o.o_custkey = c.c_custkey
WHERE
        (o.o_orderdate = "1995-03-15")
        AND (o.o_totalprice > 250000.0);
