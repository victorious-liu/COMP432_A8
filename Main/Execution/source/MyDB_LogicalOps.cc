#ifndef LOG_OP_CC
#define LOG_OP_CC

#include "MyDB_LogicalOps.h"
#include "Aggregate.h"
#include "BPlusSelection.h"
#include "MergeJoin.h"
#include "RegularSelection.h"
#include "ScanJoin.h"
#include "SortMergeJoin.h"

// This is where a logical plan gets executed.  A logical plan is a tree of LogicalJoin and
// LogicalTableScan objects, built by the A7 optimizer; execute () is called on the root
// (by SFWQuery :: execute, in Execute.cc) and recursively runs the tree, each op writing
// its result to a table and handing a reader-writer over that table back to its parent.
//
// Fill in the two methods below.  See the handout for what each stage requires, and
// MyDB_LogicalOps.h for the ExecContext that is passed in (the reader-writers of all of
// the tables, the buffer manager, the directory for temporary tables, and the stream that
// the physical plan is written to).

// runs the scan.  Stage 1: a RegularSelection over the input table.  Stage 2: the output
// knows what it is sorted on, if anything.  Stage 3: a B+-tree whose attribute is bounded
// by the predicates is read over that range only (a BPlusSelection)
MyDB_TableReaderWriterPtr LogicalTableScan :: execute (ExecContext &ctx, int depth) {

	// TODO
	returnedBaseTable = false;
	return nullptr;
}

// runs the join.  Stage 1: run the two inputs, then a ScanJoin, or a SortMergeJoin if the
// smaller input takes up more than half of the buffer.  Stage 2: a MergeJoin when both
// inputs are already sorted on the join attributes, and the output knows what it is sorted
// on.  Kill the temporary tables that you are done with
MyDB_TableReaderWriterPtr LogicalJoin :: execute (ExecContext &ctx, int depth) {

	// TODO
	returnedBaseTable = false;
	return nullptr;
}

#endif
