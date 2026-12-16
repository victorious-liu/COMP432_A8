-- Q3: aggregates with no GROUP BY
SELECT
        SUM (1),
        AVG ((o.o_totalprice - 32592.14) / 32592.14)
FROM
        orders AS o
WHERE
        (o.o_orderstatus = "F") AND
        (o.o_orderpriority < "2-HIGH" OR o.o_orderpriority = "2-HIGH");
