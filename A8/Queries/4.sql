-- Q4: GROUP BY over orders
SELECT
        AVG (o.o_totalprice),
        "priority: " + o.o_orderpriority
FROM
        orders AS o
WHERE
        (o.o_orderstatus = "F")
GROUP BY
        o.o_orderpriority;
