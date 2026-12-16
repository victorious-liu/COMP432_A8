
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

// moves it forward to the next record accepted by pred, which is compiled over checkRec; false
// when the input is exhausted.  Records that fail are skipped right here, as they are read
static bool advanceAccepted (MyDB_RecordIteratorAltPtr it, MyDB_RecordPtr checkRec, func &pred) {
	while (it->advance ()) {
		it->getCurrent (checkRec);
		if (pred ()->toBool ())
			return true;
	}
	return false;
}

void MergeJoin :: run () {

	// two left input records and two right input records, as in the SortMergeJoin's merge
	MyDB_RecordPtr leftInputRec = leftTable->getEmptyRecord ();
	MyDB_RecordPtr leftInputRecOther = leftTable->getEmptyRecord ();
	MyDB_RecordPtr rightInputRec = rightTable->getEmptyRecord ();

	// comparators that decide whether two left records have the same key
	function <bool ()> leftComp = buildRecordComparator (leftInputRec, leftInputRecOther, equalityCheck.first);
	function <bool ()> leftCompRev = buildRecordComparator (leftInputRecOther, leftInputRec, equalityCheck.first);

	// the per-side selection predicates, each over a record of its own, applied as records are read
	MyDB_RecordPtr leftCheckRec = leftTable->getEmptyRecord ();
	MyDB_RecordPtr rightCheckRec = rightTable->getEmptyRecord ();
	func leftPred = leftCheckRec->compileComputation (leftSelectionPredicate);
	func rightPred = rightCheckRec->compileComputation (rightSelectionPredicate);

	// the inputs, read once each, in the order they are stored: no sorting
	MyDB_RecordIteratorAltPtr left = leftTable->getIteratorAlt ();
	MyDB_RecordIteratorAltPtr right = rightTable->getIteratorAlt ();

	// the schema that results from combining the left and right records
	MyDB_SchemaPtr mySchemaOut = make_shared <MyDB_Schema> ();
	for (auto &p : leftTable->getTable ()->getSchema ()->getAtts ())
		mySchemaOut->appendAtt (p);
	for (auto &p : rightTable->getTable ()->getSchema ()->getAtts ())
		mySchemaOut->appendAtt (p);

	MyDB_RecordPtr combinedRec = make_shared <MyDB_Record> (mySchemaOut);
	combinedRec->buildFrom (leftInputRec, rightInputRec);

	func finalPredicate = combinedRec->compileComputation (finalSelectionPredicate);
	vector <func> finalComputations;
	for (string s : projections)
		finalComputations.push_back (combinedRec->compileComputation (s));

	// compares the two input recs
	func leftSmaller = combinedRec->compileComputation (" < (" + equalityCheck.first + ", " + equalityCheck.second + ")");
	func rightSmaller = combinedRec->compileComputation (" > (" + equalityCheck.first + ", " + equalityCheck.second + ")");
	func areEqual = combinedRec->compileComputation (" == (" + equalityCheck.first + ", " + equalityCheck.second + ")");

	MyDB_RecordPtr outputRec = output->getEmptyRecord ();

	// the left records of the current group are copied here
	MyDB_PageReaderWriter lastPage (true, *(leftTable->getBufferMgr ()));
	vector <MyDB_PageReaderWriter> allPages;

	// if we have no results...
	if (!advanceAccepted (left, leftCheckRec, leftPred) || !advanceAccepted (right, rightCheckRec, rightPred))
		return;

	// loop until one side is exhausted
	while (true) {

		bool allDone = false;
		left->getCurrent (leftInputRec);
		right->getCurrent (rightInputRec);

		if (leftSmaller ()->toBool ()) {

			if (!advanceAccepted (left, leftCheckRec, leftPred))
				allDone = true;

		} else if (rightSmaller ()->toBool ()) {

			if (!advanceAccepted (right, rightCheckRec, rightPred))
				allDone = true;

		} else if (areEqual ()->toBool ()) {

			// collect every left record that has the same key
			lastPage.clear ();
			allPages.clear ();
			allPages.push_back (lastPage);
			lastPage.append (leftInputRec);

			while (true) {

				if (!advanceAccepted (left, leftCheckRec, leftPred)) {
					allDone = true;
					break;
				}

				left->getCurrent (leftInputRecOther);

				// the same key
				if (!leftComp () && !leftCompRev ()) {
					if (!lastPage.append (leftInputRecOther)) {
						MyDB_PageReaderWriter nextPage (true, *(leftTable->getBufferMgr ()));
						lastPage = nextPage;
						allPages.push_back (lastPage);
						lastPage.append (leftInputRecOther);
					}

				// a new key
				} else {
					break;
				}
			}

			// now join every right record with the same key against the group
			while (true) {

				if (areEqual ()->toBool ()) {

					MyDB_RecordIteratorAltPtr myIterAgain;
					if (allPages.size () == 1)
						myIterAgain = allPages[0].getIteratorAlt ();
					else
						myIterAgain = getIteratorAlt (allPages);

					while (myIterAgain->advance ()) {
						myIterAgain->getCurrent (leftInputRec);
						if (finalPredicate ()->toBool ()) {
							int i = 0;
							for (auto &f : finalComputations)
								outputRec->getAtt (i++)->set (f ());
							outputRec->recordContentHasChanged ();
							output->append (outputRec);
						}
					}

				// moved past the group
				} else {
					break;
				}

				if (!advanceAccepted (right, rightCheckRec, rightPred)) {
					allDone = true;
					break;
				}

				right->getCurrent (rightInputRec);
			}
		}

		if (allDone)
			break;
	}
}

#endif
