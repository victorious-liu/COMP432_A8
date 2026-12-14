#ifndef MERGE_JOIN_H
#define MERGE_JOIN_H

#include "MyDB_TableReaderWriter.h"
#include <string>
#include <utility>
#include <vector>

// This class encapsulates a merge join: a join of two inputs that are ALREADY SORTED on the
// attributes being joined, so that no sorting is needed.  It is the last pass of the
// SortMergeJoin on its own: the two inputs are read once each, in step, and matching groups
// of records are joined.
//
// The arguments mean what they do for the SortMergeJoin: finalSelectionPredicate is checked
// on every (left, right) pair before it is output; projections build the output records;
// equalityCheck.first is the computation over the left input and equalityCheck.second the
// one over the right input that the inputs are sorted on and the merge is done on; records
// from the left (resp. right) input for which leftSelectionPredicate (resp.
// rightSelectionPredicate) is false are skipped.
//
// If the inputs are not in fact sorted on equalityCheck, the output is wrong (records are
// silently missed): it is the caller's job to know.
class MergeJoin {

public:

	MergeJoin (MyDB_TableReaderWriterPtr leftInput, MyDB_TableReaderWriterPtr rightInput,
		MyDB_TableReaderWriterPtr output, string finalSelectionPredicate,
		vector <string> projections,
		pair <string, string> equalityCheck, string leftSelectionPredicate,
		string rightSelectionPredicate);

	// execute the join
	void run ();

private:

	string finalSelectionPredicate;
	pair <string, string> equalityCheck;
	vector <string> projections;
	MyDB_TableReaderWriterPtr output;
	MyDB_TableReaderWriterPtr leftTable;
	MyDB_TableReaderWriterPtr rightTable;
	string leftSelectionPredicate;
	string rightSelectionPredicate;
};

#endif
