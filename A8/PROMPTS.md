# The stage prompts

Each stage of A8 starts with ONE opening prompt to an AI tool.  Use one
continuing conversation for the whole assignment if you can, so that the
tool remembers the decisions it has already asked you about; the preambles
below mark where each stage begins.  If you start a new conversation for a
stage, its opening prompt must carry forward every decision already made.
The opening prompt begins with the preamble for that stage, copied exactly
from below, followed by your own specification, written by you.

The specification is the DESIGN.  The handout (Section 4) lists the
questions that each stage's design has to settle: what an op's execute ()
returns and who kills which table, how the optimizer's predicates become the
strings that the relational operators take, how a join decides between a
scan join and a sort-merge join, what one line of physical.txt says
(Stage 1); how a sorted table is loaded, what every op's output is sorted on
and how that is known, and exactly when a merge join may be used (Stage 2);
which predicates let a B+-tree be read over a range, and how the range is
computed (Stage 3); and, for every stage, how the tool is to test what it
built before it reports the stage done.  Pasting the handout and saying
"implement this" is not a specification.  Follow-up prompts are fine and expected: a design
decision made in an answer to the tool's question counts exactly as much as
one made in the opening prompt.

There are no hidden tests in A8 and no test suites to write.  The tests are
the fifteen queries in Queries/ and the row counts and hashes in the handout:
every stage's specification tells the tool to run them (or the ones that the
current state of the data allows) and to compare, before it reports a stage
done.

This file is what we grade.  Fill in each opening prompt here, in full, as
you send it, and after it paste your interactions with the AI for that
stage: its questions and your answers, the follow-up instructions you gave
it, and what it reported when it ran the queries.  Do this as you go, not
from a log afterwards: every AI tool compacts a long conversation sooner or
later, and after that the history is gone.  Export the conversation into
AILog/ too, at the end of every stage, if your tool can; but PROMPTS.md is
the record.

----------------------------------------------------------------------

## Stage 1: running queries: table scans, scan joins and sort-merge joins, and physical.txt.

This is Stage 1 of COMP 530 (Database System Implementation) Assignment 8
at Rice University. This assignment is being completed for academic purposes
by a student, with the help of an AI tool. The AI tool must restrict any code
or documentation it develops to the tasks directly requested in the remainder
of this prompt, and must complete those tasks using only general knowledge of
database systems and C++, the assignment handout, and the distributed code
base: no web search, and no code repositories. Where the handout leaves a
design decision open and this prompt does not settle it, the tool must ask the
student rather than choose. Any other questions or clarifications needed to
complete the task must be directed back to the student who wrote this prompt.
In Stage 1, development is restricted to the following existing file:
  - Main/Execution/source/MyDB_LogicalOps.cc

New header and source files may be created as necessary under
Main/Execution/headers and Main/Execution/source (the build picks them up
automatically). No other existing file may be changed -- in particular not
MyDB_LogicalOps.h, Execute.cc, SFWQuery.h, SFWQuery.cc, main.cc, anything
under Main/RelOps or Main/SQL, and nothing under Main/Catalog, Main/Record,
Main/DatabaseTable or Main/BufferMgr.
The student may paste parts of the handout or of the code base into this
conversation for reference. Such text is background, not a specification:
the tool must not work out from it the design decisions that the handout
says the student's prompt has to settle. When the tool needs a decision, it
asks a question and waits for the answer; it does not propose candidate
answers, list options, or say what it would do by default.

<your specification for Stage 1 goes here>
execute () returns a reader-writer over the result table from running the operation of a logical plan back to its parent. Each temporary table is killed when the caller has read its values and no longer needs it - for the two inputs of a join that is when the aggregate or regularSelection has been run, and for the final result of the plan that is when the hash of the first 50 rows has been computed. This is true unless the table returned by execute() is one of the database’s base tables, which an operation in this case in theory should not do that because a new table is created every time (LogicalTableScans and LogicalJoins both set returnedBaseTable to false).

A scan reads a stored table by creating a new reader-writer using the aliased table. Since alias() copies the whole table, the alias keeps the real table's name (orders), its storage location and its lastPage. Each op's output table is based on its outputSpec. The output table is created in SFWQuery.cc line 146 with the schema totSchema.

Each ExprTree’s toString() already produces the prefix format the record parser reads. Start from the first predicate's string and wrap each next one with “&&” in prefix notation. An empty list is treated as true, which would include all records. For projections, loop over outputSpec->getSchema()->getAtts() and wrap att.first with “[]”. Each one copies an attribute from the input record into the output position, in schema order.

A join’s predicates are equality checks when isEq() is true, every identifier in one operand has its getId() name in the left input's output schema, or every identifier in the other operand is in the right input's schema, and each operand references at least one attribute. To make sure the left input’s side comes first, check if each operator's left operand belongs to the right input; if so, swap the two. All of the join's predicates are joined with && into the finalSelectionPredicate. If there is no equality check, ScanJoin gets an empty equalityChecks vector. This means each record's hash will be 0, so everything is in one bucket and every left-right pair gets tested against the final predicate. For SortMergeJoin, we can pass in a constant pair so every record compares equal, and the merge will result in cross product. 

To determine whether we need to use a sort-merge join when the smaller input takes up more than half of the buffer’s pages, we obtain the page counts of the inputs from the respective MyDB_TableReaderWriterPtrs by calling getNumPages() on them. The buffer size comes from calling getNumPages() from the MyDB_BufferManager class. The scan join hashes the smaller of the inputs.

Each operator is represented by one line in physical.txt. A line would provide information on the left and the right input (what was scanned, what it was sorted on if applicable, the predicates if applicable. If an input was absorbed into the join rather than running it, mention that it was “folded into the join”), followed by the type of join algorithm that was run with its corresponding predicates and temporary tables that were created (including how many records were produced). For stage 2, the sort orders will also be provided, so it must be indicated whether each of the tables is sorted or not - also note that an output can be not sorted if the sorted key’s attributes are projected away. The depth in the tree is shown by the indentations. Also note that the WHERE predicates are pushed down to the input scans, and the order in which the tables are joined can be different if the optimizer chooses to switch them.

For example, here is the following query 6:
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

It would correspond to a physical plan of the following:
(left input: scan of lineitem (not sorted) folded into the join, predicate && (< ([l_l_shipdate], [l_l_commitdate]), ...)) (right input: scan of orders (not sorted) folded into the join, predicate == ([o_o_orderstatus], string[F])) SORT MERGE JOIN on [l_l_orderkey] = [o_o_orderkey], predicate == ([o_o_orderkey], [l_l_orderkey]) -> tempTable0: 99704 records, not sorted (inputs: 7367 and 1465 pages, buffer 1024 pages) AGGREGATE (hash-based), 1 grouping attribute, 1 aggregate -> aggOut: 2 groups PROJECT 2 expressions -> out: 2 records

Given that a LogicalTableScan under a join need not be run at all given that the join can read the base table and apply the scan’s predicate as its leftSelectionPredicate or rightSelectionPredicate, you would fold table scans into the join above them instead of running the scans separately when there is a join parent involved. B+ tree scans must still run due to the low and high range that can be passed in to limit its output - on the other hand, a ScanJoin adds every single page and then applying the predicate afterwards

The AI should test this new functionality by first creating/loading smaller sized tables (nation, region, supplier) and creating some queries that only use them.  There is also a --plan-only command option which optimizes and prints the logical plan without running anything. I’ve been explicitly told that AI should not test All.sql as a baseline (no sort attributes) and record the rows, hash, and seconds it takes and instead the human will do it (but feel free to provide commands on how to do so).


<your interactions with the AI for Stage 1 go here, as they happen>
I've read the code Stage 1 touches: the two TODO methods in MyDB_LogicalOps.cc, Execute.cc, the optimizer in SFWQuery.cc, the relational operators, main.cc and the ExprTree API. I'll work in the A8/ copy, since its PROMPTS.md holds your Stage 1 prompt and its Build/tpch holds the data.

scons isn't installed here. To build, I'll use a script in my scratch folder that compiles the same sources with the same flags, so nothing in the repo changes. I haven't written any code yet. Your specification leaves these points open:

Equality-check condition. The definition says every identifier in one operand is in the left input's output schema, "or" every identifier in the other operand is in the right input's schema. Can you restate the exact condition a predicate must meet to count as an equality check?

Sort-merge join with more than one equality check. SortMergeJoin takes a single pair. When a join has several equality checks, which one becomes that pair?

Where temporary tables are stored. Each outputSpec comes from the optimizer with the storage location tempTableLocN, which is relative to the current directory. ExecContext also provides tempDir. Where should the file for each op's output table go?

physical.txt details:

a. In your Q6 example, the lineitem predicate is shown as && (< ([l_l_shipdate], [l_l_commitdate]), ...). Should a predicate be written out in full, or shortened? If shortened, how?
b. A join's input is not always a folded scan. It can be another join's temporary table, or a scan that actually ran (for example, over a B+-tree). How should such an input be described in the parent join's "(left input: …)" / "(right input: …)" part?
c. In a single-table query, the scan runs at the root on its own. What should its line say?
d. How should the "on …" part look when a join has several equality checks, or none? How should a folded scan with no predicate be shown?
Once you answer, I'll implement Stage 1. I'll test it on nation, region and supplier only, running both a scan join and a forced sort-merge join (with a small --pages). I won't run All.sql, and I'll give you the commands to run it yourself.

I've installed scons now actually. As for your questions:
1. For an equality check, one side of the predicate must match with one input (either left or right), and the other side must match with the other input
2. Ideally check both but if not possible, take the first pair
3. The storage tempTableLocN
4. a) The predicate should be written out in full and not shortened like in the example. b) If there isn't a folded scan please write the scan in full. c) The line should just mention the details regarding the scan running the root on its own. d) Display as much information that is needed (for example, don't hesitate to show several equality checks)

Stage 1 is implemented and passes all my tests on nation, region and supplier. The only file changed is MyDB_LogicalOps.cc. I haven't run All.sql; the commands for you are at the end.

How your answers were applied:

Equality checks: a top-level = counts when one operand uses only the left input's attributes and the other uses only the right input's, in either order, and each operand uses at least one attribute. If needed, the pair is swapped so the left input's side comes first.
Sort-merge join with several equality checks: SortMergeJoin takes a single pair, so it gets the first check. The full && predicate still applies all the others. With no equality check it gets the constant pair int[0]/int[0], which makes it a cross product. A scan join gets every equality check.
Temporary tables: each op writes to its outputSpec as given (tempTableN at tempTableLocN). A join kills its temporary inputs once it has run. Base tables are never killed.
Folding: a scan under a join is folded into the join, unless the table is a B+-tree. In that case the scan runs on its own and the join's line describes it in full.
physical.txt: predicates are written out in full, and every equality check is shown. A join whose input is another join names that join's temporary table and record count. A scan at the root gets its own TABLE SCAN line. Lines appear in execution order, so an inner join comes before its parent and is indented one level deeper.
To get the record counts, each op reads its output table once more after running.

Testing: scons still wasn't visible from my shell, so I built with a script in the scratch folder that uses the same sources and flags. It built with no errors or warnings. I ran 10 queries at the default 1024 pages and at --pages 8; the small buffer forces the sort-merge join on the supplier-to-supplier joins.

Ground truth: every result matched answers I computed in Python straight from the .tbl files. That includes the group sums in the three-way join (for example, AMERICA 7211803.95 and 958 rows), 9580 rows for an equality on an expression, and 4851 rows for the cross product, which is 99×98/2.
Sort-merge vs scan join: the sort-merge join ran with one equality check, with two, and with none, and each gave the same row count and hash as the scan join.
Cleanup: no tempTableLoc* files were left after any run.
physical.txt only keeps the last query of a run, which is why I tested each query separately.

To run All.sql yourself, from A8/Build:


scons            # answer 1
cd bin
./sqlUnitTest myCat . < ../../Queries/CreateTables.sql
./sqlUnitTest myCat . < ../../Queries/LoadTables.sql
./sqlUnitTest myCat . < ../../Queries/All.sql > all_out.txt
grep -E "^rows|Query time" all_out.txt
LoadTables.sql reads from ../../tpch/, which from Build/bin means A8/tpch. Your data is in A8/Build/tpch, so either change those paths to ../tpch/ or move the folder. To keep the physical plan for one query, run that query's file on its own, for example < ../../Queries/6.sql, then open physical.txt.

I haven't added anything to PROMPTS.md. Its instructions say you record these questions and answers yourself as you go.

Every single execute () returned a nullptr when I ran ./sqlUnitTest myCat . < ../../Queries/All.sql > all_out.txt

I found the cause: the sqlUnitTest you ran is stale.

A8/Build/bin/sqlUnitTest and MyDB_LogicalOps.o were built at 17:41.
My edit to MyDB_LogicalOps.cc was saved at 17:52.
So the binary still contains the original stub code, and every query printed "execute () returned nullptr". The source file is fine: it has no TODOs left, and the build in my scratch folder passed all the tests from my last message.

Rebuild, then rerun the queries. Your loaded tables (myCat and the .bin files) are still valid, so you don't need to create or load anything again:


cd A8/Build
scons            # answer 1; it should recompile MyDB_LogicalOps.cc and relink
cd bin
ls -la sqlUnitTest        # timestamp should now be after 17:52
./sqlUnitTest myCat . < ../../Queries/All.sql > all_out.txt
grep -E "^rows|Query time" all_out.txt
If scons says everything is up to date and doesn't recompile, run scons -c first and then scons again, to force a clean build.
----------------------------------------------------------------------

## Stage 2: sorted tables, sort orders, and the merge join.

This is Stage 2 of COMP 530 (Database System Implementation) Assignment 8
at Rice University. This assignment is being completed for academic purposes
by a student, with the help of an AI tool. The AI tool must restrict any code
or documentation it develops to the tasks directly requested in the remainder
of this prompt, and must complete those tasks using only general knowledge of
database systems and C++, the assignment handout, and the distributed code
base: no web search, and no code repositories. Where the handout leaves a
design decision open and this prompt does not settle it, the tool must ask the
student rather than choose. Any other questions or clarifications needed to
complete the task must be directed back to the student who wrote this prompt.
In Stage 2, development is restricted to the following existing files:
  - Main/Execution/source/MyDB_LogicalOps.cc
  - Main/RelOps/source/MergeJoin.cc
  - Main/SQLTest/source/main.cc (only the part marked Stage 2: loading a
    sorted table)

New header and source files may be created as necessary under
Main/Execution/headers, Main/Execution/source, Main/RelOps/headers and
Main/RelOps/source (the build picks them up automatically). No other existing
file may be changed -- in particular not MyDB_LogicalOps.h, MergeJoin.h,
Execute.cc, SFWQuery.h, SFWQuery.cc, the other relational operators, anything
under Main/SQL, and nothing under Main/Catalog, Main/Record,
Main/DatabaseTable or Main/BufferMgr.
The student may paste parts of the handout or of the code base into this
conversation for reference. Such text is background, not a specification:
the tool must not work out from it the design decisions that the handout
says the student's prompt has to settle. When the tool needs a decision, it
asks a question and waits for the answer; it does not propose candidate
answers, list options, or say what it would do by default.

<your specification for Stage 2 goes here>
The records can first go into a scratch table with loadFromTextFile so that it’s filled in file order. sort() is called with run size being runSizeFor(myMgr), lhs and rhs being empty records, and the target being the actual table’s reader writer. Afterwards, we can delete the scratch table using killTable(). For the stats, res is just the pair that the scratch load returned. Sorting just reorders the same records, so the distinct-value counts and tuple count are still exact. The existing setDistinctValues, setTupleCount and saveCatalog() then record them along with the new lastPage and the sort attribute.

In terms of every table a plan is sorted on and where the answer is recorded so that the op above can see it, here are the following cases for these kinds of tables.
Base table: the attribute comes from the catalog. alias() adds the alias prefix to it along with the schema, so orders AS o is sorted on o_o_orderkey, which matches the names the predicates use.
Output of a scan: RegularSelection reads the input in stored order and writes matching rows in that order. The order stays only if the sort attribute is one of the projected columns.
Output of a merge join and sort-merge join: the output comes out in merge order on the equality pair (l, r), and l == r in every output row, so the output is sorted under either name. I record l's getId() if it is in the output schema, otherwise r's. If neither is projected, the output is none.
Output of a scan join: the larger input is scanned in stored order, and each search record's matches are appended right away. So the output keeps the scanned side's order. The scanned side is left when leftPages >= rightPages and right otherwise, matching the constructor's swap. The output comes from that side's sort attribute if it is projected, or its equality partner if only the partner is projected. 
Output of an aggregate: it is hash-based so it writes groups in the order they were first seen in the input, not in key order. Its output columns are also new attributes that no input sort attribute refers to. Execute.cc's aggOut has no sort attribute, which is ok.

Use a merge join when at least one of the join's equality checks qualifies. Assuming the left side first, a check qualifies when l and r are both bare identifiers (using isId()), l/r->getId() equals the left/right input's getSortAtt(), and neither input's sort attribute is none. When more than one equality check qualifies, use the first one in predicate order. When none qualifies, use a SortMergeJoin if the smaller input takes up more than half the buffer's pages and ScanJoin otherwise. 

MergeJoin reuses the last pass of SortMergeJoin, with the two sorted-run iterators replaced by plain sequential scans. Each input is read once, page by page in stored order, through left/rightTable->getIteratorAlt(). Use getCurrent() and advanceI() to return records back to the caller, and records that fail are dropped immediately, so there's no extra pass. The loop compares the current left and right records with the compiled <, > and == over equalityCheck and advances whichever side is smaller. It should never sort, nor read the tables twice. 

In terms of the AI testing this new functionality, we can use the Stage 1 heap results as the golden standard. Sorting the tables only changes how a query runs, not what it returns, so every query should give the same row count and hash with sorted tables as with heap files. Also, we can check that physical.txt shows a MERGE JOIN where one should happen.


<your interactions with the AI for Stage 2 go here, as they happen>
I've read the MergeJoin stub, the sort() API, the sorted-load section of main.cc, and how tables store their file type and sort attribute (default "none"). Your specification covers most of Stage 2, but a few points are still open:

Where the sort order is recorded. Your spec says what each op's output is sorted on, but not where that answer is stored so the op above can read it. Where should each op record the sort attribute of the table it returns?

The scratch table for loading a sorted table. What name and storage location should the scratch table have?

Test scope. Which tables should I store sorted, and on which attributes? Which queries may I run against them: only queries over nation, region and supplier, as in Stage 1, or also the fifteen in Queries/?

A wording check. The MergeJoin paragraph says to use getCurrent() and advanceI(). The iterator has getCurrent() and advance(), and no advanceI(). Does that sentence mean advance()?

1. The sort attribute can return it in the output
2. ExecContext's tempDir should work unless there's somewhere better
3. You can limit the queries to the small tables once again and try a combination of which tables to store sorted, taking note to record the speedup from the queries based on which tables are sorted.
4. Yes advance()

Thanks, that settles everything:

Each op records its sort attribute on the table it returns, using setSortAtt on the outputSpec.
The scratch table goes in the table directory. That is the same directory ExecContext uses as tempDir; main.cc has no ExecContext, so I'll use its tableDir directly. I'll name it <table>_scratch.bin.
I'll read input with advance().
Before writing the loader, I'll check whether loadFromTextFile empties the table first, and where buildRecordComparator is declared.

sort() only appends, so the reload must first empty the real table, as loadFromTextFile does, or records get doubled. I'm writing the sorted load in main.cc next.

loadFromTextFile already prints a "Loaded N records" line, so I'll change my extra line to say only that the table was sorted.

The merge join is done; I'm now updating MyDB_LogicalOps.cc to track sort attributes, pick merge joins, and print sort orders in physical.txt.

Edits applied. Next I'll rebuild with my scratch script.

The build succeeds, with the warnings coming from existing headers rather than my changes. I'm setting up three test databases with different sorted-table layouts next.

Every load reported 0 records, so I'll check the generated setup file.

The setup file looks right, yet even the heap database loaded nothing. You may have moved the data folder, as I suggested last time, so I'll check where the `.tbl` files are now.

The data now lives in `A8/tpch`, so I'll point the setup files there and load again.

All four databases loaded, and no scratch files were left behind. Next I'll confirm the files really are stored sorted by reading them back in stored order, and check what the catalog recorded.

Supplier in database B is sorted on s_nationkey, per the catalog (sorted file, lastPage 11). Next I'm running all ten test queries on the four databases at both buffer sizes.

All four databases return identical results, matching the Stage 1 hashes, and the merge joins show up where expected. I'm checking the sort annotations in physical.txt for the propagation cases next.

The annotations check out: each output shows as "not sorted" because its merge key isn't projected, as your rules require. I'm testing the two cases still untried, a merge-join output feeding a second merge join and a root scan that keeps its order.

Both merge join variants agree with the heap run, and the outer join correctly inherits the inner join's sort order on s2_s_suppkey. I'm pulling together the median timings of 5 runs per query, database and buffer size next.

Stage 2 is implemented, and every test returns the same row count and hash on sorted tables as on heap tables. Those also match the Stage 1 results, which were checked against Python. Merge joins appear in physical.txt exactly where your rules call for them.

What changed:

main.cc, the sorted load: the text file is loaded into a scratch table <table>_scratch.bin in the table directory, sorted with sort() into the real table, and the scratch table is killed. The counts from the scratch load are saved to the catalog.
MergeJoin.cc: it is the last pass of the sort-merge join, reading each input once in stored order with getIteratorAlt() and advance(). Records that fail their side's predicate are skipped as they are read. It never sorts.
MyDB_LogicalOps.cc:
Each op records its output's sort attribute with setSortAtt on its outputSpec, following your rules for scans, merge joins, sort-merge joins and scan joins.
A merge join is used for the first equality check whose two sides are bare identifiers matching the inputs' sort attributes.
physical.txt now shows "sorted on X" or "not sorted" for every input and output.
Two things I decided that your spec didn't cover; please confirm or change them:

Reloading a sorted table: sort() only appends, so the load empties the real table first, the same way loadFromTextFile does. Without this, reloading would double the records.
B+-tree tables count as unsorted in Stage 2: in Stage 2 a B+-tree is read page by page, which isn't key order. So I treat a B+-tree base table as not sorted, even though the catalog lists a sort attribute for it.
Tests: I ran 12 queries on nation, region and supplier against four databases, at 1024 and 8 buffer pages:

Heap: nothing sorted.
A: every table sorted on its own key.
B: supplier sorted on s_nationkey, nation on n_nationkey.
C: nation sorted on n_regionkey, region on r_regionkey.
The sort order carried up through the plan correctly in both cases that test it:

Scan join → merge join (B): a scan join scanned nation (sorted on n_n_nationkey), so its output stayed sorted. The join above it then became a merge join with supplier.
Merge join → merge join (A): a supplier self-join's output came out sorted on s2_s_suppkey, which made a second merge join possible.
Timings: median of 5 runs, in milliseconds. SJ = scan join, SMJ = sort-merge join, MJ = merge join.

Query	Buffer	Heap	A	B	C
T6: supplier self-join on nationkey and suppkey	8 pages	325 (SMJ)	8.9 (MJ)	297 (MJ)	323 (SMJ)
T10: supplier self-join on suppkey, then nation	8 pages	35.6 (SMJ+SJ)	9.5 (MJ+SJ)	48.6	36.2
T11: three-way supplier join on suppkey	8 pages	39.5 (SMJ+SJ)	16.2 (MJ+MJ)	55.4	54.6
T7: supplier self-join on nationkey, filtered both sides	8 pages	11.5 (SMJ)	11.9	9.5 (MJ)	11.7
T6	1024 pages	5.7 (SJ)	8.7 (MJ)	301 (MJ)	6.3 (SJ)
T11	1024 pages	9.9 (SJ+SJ)	15.6 (MJ+MJ)	10.0	9.5
Small buffer: when the inputs don't fit, a merge join avoids sorting. That makes it up to about 36× faster than the sort-merge join.
Full buffer: on these tiny tables an in-memory scan join beats the merge join by about 1.5×, but the rules still pick the merge join whenever one qualifies.
Database B, T6: this query is slow whichever join runs (about 300 ms). B is sorted on s_nationkey, so the rules merge on that, the first qualifying check. Each nation has about 400 suppliers per side, so each group tests about 160,000 pairs. The sort-merge join in the heap database is just as slow, because it also uses the first pair, which is nationkey. That follows directly from the "first in predicate order" rule.
The scratch folder still uses my build script, so A8/Build/bin/sqlUnitTest doesn't have the Stage 2 code yet. Rebuild with scons before running anything there.
----------------------------------------------------------------------

## Stage 3: B+-trees for selections.

This is Stage 3 of COMP 530 (Database System Implementation) Assignment 8
at Rice University. This assignment is being completed for academic purposes
by a student, with the help of an AI tool. The AI tool must restrict any code
or documentation it develops to the tasks directly requested in the remainder
of this prompt, and must complete those tasks using only general knowledge of
database systems and C++, the assignment handout, and the distributed code
base: no web search, and no code repositories. Where the handout leaves a
design decision open and this prompt does not settle it, the tool must ask the
student rather than choose. Any other questions or clarifications needed to
complete the task must be directed back to the student who wrote this prompt.
In Stage 3, development is restricted to the following existing file:
  - Main/Execution/source/MyDB_LogicalOps.cc

New header and source files may be created as necessary under
Main/Execution/headers and Main/Execution/source (the build picks them up
automatically). No other existing file may be changed -- in particular not
MergeJoin.cc and main.cc (Stage 2 is closed), MyDB_LogicalOps.h, Execute.cc,
SFWQuery.h, SFWQuery.cc, anything under Main/RelOps or Main/SQL, and nothing
under Main/Catalog, Main/Record, Main/DatabaseTable or Main/BufferMgr.
The student may paste parts of the handout or of the code base into this
conversation for reference. Such text is background, not a specification:
the tool must not work out from it the design decisions that the handout
says the student's prompt has to settle. When the tool needs a decision, it
asks a question and waits for the answer; it does not propose candidate
answers, list options, or say what it would do by default.

<your specification for Stage 3 goes here>

A B+-tree range read is possible when the scan's input is a B+-tree table and at least one top-level conjunct satisfies the following conditions: it is ==, < or >, one side is an identifier whose getId() equals the alias's sort attribute, and the other side is a constant. When several such conjuncts are present, the low and high bounds are computed by taking the maximum of all lows and minimum of all highs. When only one end is given, use the type’s extreme values (ex. INT_MAX). The bounds are typed with the tree attribute's type in the table schema. 

A B+-tree is not sorted, so we can’t use it in merge join. It’s only sorted if inputSpec->getFileType() == "sorted" and for a B+-tree table the output is always "none". By default, the records will be in arrival order. 

If a child is a table scan and usesBPlusTree is false, the join folds it. Otherwise the child is a join or a B+-tree scan, and the join calls execute(ctx, depth + 1). A B+-tree scan runs BPlusSelection into a temporary table with sort attribute "none". Every op writes its line after it runs, indented by depth. A child that runs writes its own line at depth + 1 when it finishes, with its output table and count. The join writes the line for each folded child at depth + 1, just before its own line. The join then writes its own line at depth. 

In terms of AI testing this new functionality, similar to stage 2, use the heap file as reference and check physical.txt which operator ran. Then time the queries to see if we gained any speedup from using B+-trees for selections. 


<your interactions with the AI for Stage 3 go here, as they happen>
I've read BPlusSelection, the B+-tree reader-writer and the attribute-value types. A B+-tree reader-writer can be built over the aliased table so that attribute names match the predicates. It only reads the tree, so it changes nothing.

Your specification covers most of Stage 3, but three points are still open:

The upper extreme for string trees. For an INT tree a missing bound becomes INT_MAX or INT_MIN. What should a missing low or high bound be when the tree's attribute is a STRING (or a DOUBLE)?

What counts as a "constant". For the side compared against the tree attribute, does "constant" mean only a single literal, such as int[5], double[...] or string[...]? Or does it include an expression with no identifiers in it, such as 3 + 4?

physical.txt lines for folded scans. In Stage 1 a folded scan was described inside the join's line, as "(left input: … folded into the join …)". Under the Stage 3 rules, each folded child also gets its own line at depth + 1, just before the join's line.

What should a folded child's own line say?
Should the join's line keep its "(left input: …) (right input: …)" descriptions?

1. The low or high bound for a string would be however strings are compared (i.e. ascii values). For double it would be the largest or smallest possible double value
2. An expression with no identifiers in it
3. The folded child's own line should mention its inputs, predicate, the type of operation (same jist)

Stage 3 is implemented in MyDB_LogicalOps.cc, the only file changed. All 21 test queries give the same row count and hash on both B+-tree databases as on the heap.

What it does:

Range reads: a scan over a B+-tree table reads only a range of the tree when a top-level conjunct qualifies. That means ==, < or > between the tree's attribute and an expression with no identifiers, on either side.
Each such conjunct contributes a bound. The range uses the largest low and the smallest high.
A missing end becomes the extreme of the attribute's type: INT_MIN/INT_MAX, the most negative or largest double, or "" and a string of \x7f (the highest ASCII character).
The constant is evaluated by compiling it over an empty record of the table.
The bounds are inclusive, so BPlusSelection still applies the whole predicate.
Output order: the output of a B+-tree scan is recorded as unsorted.
Folding: under a join, a scan that uses its B+-tree runs on its own. Any other scan is folded, including a scan of a B+-tree table with no usable conjunct.
physical.txt: each op writes its line when it finishes. A folded scan gets its own TABLE SCAN … folded into the join above line at depth + 1, just before the join's line. The join's line is unchanged from Stage 1.
Tests: I used two new databases:

T1: supplier as a B+-tree on s_suppkey (INT), nation on n_name (STRING).
T2: supplier on s_acctbal (DOUBLE), nation on n_regionkey (INT).
Region stayed a heap. Besides the 12 earlier queries, I added 9 that cover:

an INT range with both ends;
a constant expression on the left (5000 + 7 = s_suppkey);
a flipped DOUBLE comparison with one end only;
STRING equality, and a STRING low bound only (whose high end becomes the largest string);
an empty range, which returns 0 rows;
an OR on the key, which correctly doesn't use the tree;
B+-tree scans under joins, one with several combined bounds and one with both sides using their trees.
physical.txt showed the expected operator and range in each case, for example [10, 500], [5007, 5007] and ["R", (largest string)].

Timings: median of 7 runs, in milliseconds.

Query	Heap	B+-tree
T13: 100 < s_suppkey < 150	1.69	0.57
T14: s_suppkey = 5007	1.35	0.42
T15: s_acctbal > 9990	1.32	0.51
T18: empty range	1.43	0.45
T12: s_acctbal < 0 (about 9% of rows)	1.81	1.06
T20: under a join, s_suppkey in [10, 500]	1.84	1.08
T20 in T2: tree on s_acctbal, range > 1000 (about 90% of rows)	1.84	2.00
T21 in T1: n_name < "Z" (every nation)	1.25	1.63
T16/T17: nation (2 pages)	~0.3	~0.3
Selective ranges: on supplier, a range read is about 3× faster than a full scan.
Ranges that match most rows: these are slower than a heap scan. The tree reads nearly every leaf, and as a B+-tree supplier takes 24 pages instead of 12 as a heap. Your rule uses the tree whenever a conjunct qualifies, however much of the table the range covers.
Tiny tables: nation is too small to show any difference.
The binary in A8/Build/bin was built before these changes. Run scons again before using it.
----------------------------------------------------------------------
