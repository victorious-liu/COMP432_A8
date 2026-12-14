-- Loads the eight TPC-H tables from the text files, which this assumes are in a directory
-- called tpch next to Build (edit the paths if yours are elsewhere).  Run from Build/bin:
--
--     ./sqlUnitTest myCat . < ../../Queries/LoadTables.sql
--
-- Loading prints the number of records and the time for each table.  lineitem has 6,001,215
-- records; as a heap file it loads in well under a minute on a laptop.  Loading a SORTED table
-- takes longer (it is sorted on the way in), and loading a B+-tree takes a lot longer for a
-- big table; see the handout.

LOAD customer FROM ../../tpch/customer.tbl;
LOAD lineitem FROM ../../tpch/lineitem.tbl;
LOAD nation FROM ../../tpch/nation.tbl;
LOAD orders FROM ../../tpch/orders.tbl;
LOAD part FROM ../../tpch/part.tbl;
LOAD partsupp FROM ../../tpch/partsupp.tbl;
LOAD region FROM ../../tpch/region.tbl;
LOAD supplier FROM ../../tpch/supplier.tbl;
