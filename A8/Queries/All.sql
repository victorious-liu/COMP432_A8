-- runs the fifteen queries, one after the other
-- Q1: a very selective selection on lineitem
SELECT
        l.l_comment
FROM
        lineitem AS l
WHERE
        (l.l_shipdate = "1994-05-12") AND
        (l.l_commitdate = "1994-05-22") AND
        (l.l_receiptdate = "1994-06-10");

-- Q2: a selection with arithmetic in the predicate
SELECT
        l.l_orderkey
FROM
        lineitem AS l
WHERE
        (l.l_shipinstruct = "TAKE BACK RETURN") AND
        (l.l_extendedprice / l.l_quantity > 1759.6) AND
        (l.l_extendedprice / l.l_quantity < 1759.8);

-- Q3: aggregates with no GROUP BY
SELECT
        SUM (1),
        AVG ((o.o_totalprice - 32592.14) / 32592.14)
FROM
        orders AS o
WHERE
        (o.o_orderstatus = "F") AND
        (o.o_orderpriority < "2-HIGH" OR o.o_orderpriority = "2-HIGH");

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

-- Q5: lots of aggregates over a range of ship dates
SELECT
        "return flag was " + l.l_returnflag,
        SUM (l.l_quantity),
        SUM (l.l_extendedprice),
        SUM (l.l_extendedprice * (1 - l.l_discount)),
        SUM (l.l_extendedprice * (1 - l.l_discount) * (1 + l.l_tax)),
        AVG (l.l_quantity),
        AVG (l.l_extendedprice),
        AVG (l.l_discount),
        SUM (1)
FROM
        lineitem AS l
WHERE
        (l.l_shipdate < "1998-12-01") AND
        (l.l_shipdate > "1998-06-01")
GROUP BY
        l.l_returnflag;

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

-- Q7: a five-way join, with a large result
SELECT
        ps.ps_partkey,
        AVG (ps.ps_supplycost)
FROM
        part AS p
        JOIN partsupp AS ps ON p.p_partkey = ps.ps_partkey
        JOIN supplier AS s ON s.s_suppkey = ps.ps_suppkey
        JOIN nation AS n ON s.s_nationkey = n.n_nationkey
        JOIN region AS r ON n.n_regionkey = r.r_regionkey
WHERE
        (r.r_name = "AMERICA")
GROUP BY
        ps.ps_partkey;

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

-- Q9: lineitem joined with itself (suppliers who were late on orders that someone else returned)
SELECT
        "name: " + s.s_name,
        n.n_name,
        SUM (1)
FROM
        supplier AS s
        JOIN lineitem AS l1 ON s.s_suppkey = l1.l_suppkey
        JOIN orders AS o ON o.o_orderkey = l1.l_orderkey
        JOIN lineitem AS l2 ON l2.l_orderkey = l1.l_orderkey
        JOIN nation AS n ON s.s_nationkey = n.n_nationkey
WHERE
        (l2.l_shipinstruct = "TAKE BACK RETURN")
        AND (o.o_orderstatus = "F")
        AND (l1.l_receiptdate > l1.l_commitdate)
        AND (o.o_orderpriority < "2-HIGH" OR o.o_orderpriority = "2-HIGH")
        AND (NOT l2.l_suppkey = l1.l_suppkey)
GROUP BY
        s.s_name, n.n_name;

-- Q10: two copies of nation and of region, and a disjunction that spans tables
SELECT
        "date was " + o.o_orderdate,
        SUM (1)
FROM
        orders AS o
        JOIN customer AS c ON o.o_custkey = c.c_custkey
        JOIN nation AS n1 ON c.c_nationkey = n1.n_nationkey
        JOIN region AS r1 ON n1.n_regionkey = r1.r_regionkey
        JOIN nation AS n2 ON c.c_nationkey = n2.n_nationkey OR n1.n_regionkey = n2.n_regionkey
        JOIN region AS r2 ON n2.n_regionkey = r2.r_regionkey
WHERE
        (r1.r_name = "AMERICA")
        AND (r2.r_name = "AMERICA" OR r2.r_name = "MIDDLE EAST")
        AND (o.o_orderstatus = "F")
        AND (o.o_orderpriority < "2-HIGH" OR o.o_orderpriority = "2-HIGH")
        AND (o.o_orderdate > "1995-01-01" OR o.o_orderdate = "1995-01-01")
        AND (o.o_orderdate < "1996-12-31" OR o.o_orderdate = "1996-12-31")
GROUP BY
        o.o_orderdate;

-- Q11: orders that shipped something by truck and something by rail
SELECT
        c.c_name,
        n.n_name,
        SUM (1)
FROM
        orders AS o
        JOIN lineitem AS l1 ON o.o_orderkey = l1.l_orderkey
        JOIN lineitem AS l2 ON o.o_orderkey = l2.l_orderkey
        JOIN customer AS c ON c.c_custkey = o.o_custkey
        JOIN nation AS n ON n.n_nationkey = c.c_nationkey
WHERE
        (o.o_orderstatus = "F")
        AND (l1.l_shipmode = "TRUCK")
        AND (l2.l_shipmode = "RAIL")
GROUP BY
        n.n_name, c.c_name;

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

-- Q14: who supplies a small range of parts, and at what cost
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
        AND (p.p_partkey < 150010);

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

