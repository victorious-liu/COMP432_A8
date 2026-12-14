-- Q2: a selection with arithmetic in the predicate
SELECT
        l.l_orderkey
FROM
        lineitem AS l
WHERE
        (l.l_shipinstruct = "TAKE BACK RETURN") AND
        (l.l_extendedprice / l.l_quantity > 1759.6) AND
        (l.l_extendedprice / l.l_quantity < 1759.8);
