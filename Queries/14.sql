-- Q14: who supplies a small range of parts, and at what cost.  (The range is stated on
-- both p_partkey and ps_partkey: the optimizer does not infer one from the other)
SELECT
        p.p_name,
        s.s_name,
        ps.ps_supplycost
FROM
        part AS p
        JOIN partsupp AS ps ON p.p_partkey = ps.ps_partkey
        JOIN supplier AS s ON ps.ps_suppkey = s.s_suppkey
WHERE
        (p.p_partkey > 150000)
        AND (p.p_partkey < 150010)
        AND (ps.ps_partkey > 150000)
        AND (ps.ps_partkey < 150010);
