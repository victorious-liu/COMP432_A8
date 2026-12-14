-- Q6: lineitem joined with orders
SELECT
        l.l_shipmode,
        SUM (1)
FROM
        orders AS o JOIN lineitem AS l ON o.o_orderkey = l.l_orderkey
WHERE
        (o.o_orderstatus = "F")
        AND (l.l_shipmode = "TRUCK" OR l.l_shipmode = "RAIL")
        AND (l.l_commitdate < l.l_receiptdate)
        AND (l.l_shipdate < l.l_commitdate)
GROUP BY
        l.l_shipmode;
