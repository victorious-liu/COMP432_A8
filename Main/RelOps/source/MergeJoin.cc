
#ifndef MERGE_JOIN_C
#define MERGE_JOIN_C

#include "MergeJoin.h"
#include "MyDB_Record.h"
#include "MyDB_PageReaderWriter.h"
#include "MyDB_TableReaderWriter.h"
#include "Sorting.h"
#include <iostream>

// Stage 2: a join of two inputs that are already sorted on the join attributes, with no
// sorting.  The merge itself is the last pass of SortMergeJoin.cc; the difference is where
// the records come from (the input tables, read once each, in the order they are stored),
// and that the per-side selection predicates have to be applied as the records are read

MergeJoin :: MergeJoin (MyDB_TableReaderWriterPtr leftInputIn, MyDB_TableReaderWriterPtr rightInputIn,
	MyDB_TableReaderWriterPtr outputIn, string finalSelectionPredicateIn,
	vector <string> projectionsIn, pair <string, string> equalityCheckIn,
	string leftSelectionPredicateIn, string rightSelectionPredicateIn) {

	output = outputIn;
	finalSelectionPredicate = finalSelectionPredicateIn;
	projections = projectionsIn;
	equalityCheck = equalityCheckIn;
	leftTable = leftInputIn;
	rightTable = rightInputIn;
	leftSelectionPredicate = leftSelectionPredicateIn;
	rightSelectionPredicate = rightSelectionPredicateIn;
}

void MergeJoin :: run () {

	// TODO
	cout << "MergeJoin :: run () is not implemented yet.\n";
}

#endif
