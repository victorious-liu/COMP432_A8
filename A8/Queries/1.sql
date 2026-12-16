-- Q1: a very selective selection on lineitem
SELECT
        l.l_comment
FROM
        lineitem AS l
WHERE
        (l.l_shipdate = "1994-05-12") AND
        (l.l_commitdate = "1994-05-22") AND
        (l.l_receiptdate = "1994-06-10");
