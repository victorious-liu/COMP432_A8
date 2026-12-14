-- Q15: the line items of one order, with their parts
SELECT
        l.l_linenumber,
        l.l_quantity,
        p.p_name,
        o.o_orderdate
FROM
        lineitem AS l
        JOIN part AS p ON l.l_partkey = p.p_partkey
        JOIN orders AS o ON l.l_orderkey = o.o_orderkey
WHERE
        (l.l_orderkey = 1234567);
