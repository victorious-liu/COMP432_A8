#ifndef LOG_OP_CC
#define LOG_OP_CC

#include "MyDB_LogicalOps.h"
#include "Aggregate.h"
#include "BPlusSelection.h"
#include "MergeJoin.h"
#include "RegularSelection.h"
#include "ScanJoin.h"
#include "SortMergeJoin.h"
#include <climits>
#include <limits>
#include <set>
#include <sstream>

// This is where a logical plan gets executed.  A logical plan is a tree of LogicalJoin and
// LogicalTableScan objects, built by the A7 optimizer; execute () is called on the root
// (by SFWQuery :: execute, in Execute.cc) and recursively runs the tree, each op writing
// its result to a table and handing a reader-writer over that table back to its parent.
//
// Stage 1 design (see PROMPTS.md):
//
//  - execute () returns a reader-writer over a new table built from the op's outputSpec
//    (name tempTableN, storage location tempTableLocN); returnedBaseTable is always false.
//    The caller kills the table when it has read it: a join kills its inputs once the join
//    has run, and Execute.cc kills the root's table.
//  - A scan whose parent is a join is not run: the join reads the stored table through a new
//    reader-writer over the aliased table, and applies the scan's predicates as its left or
//    right selection predicate ("folded into the join").  A scan over a B+-tree is not folded;
//    it runs on its own.  Base tables are never killed.
//  - Predicate lists become one string: the first predicate's toString (), each next one
//    wrapped as && (sofar, next); an empty list is bool[true].  Projections are [att] for
//    every attribute of outputSpec's schema, in schema order.
//  - An equality check is a top-level = whose one operand refers only to (at least one)
//    attribute of one input and whose other operand refers only to (at least one) attribute
//    of the other input; the pair is ordered (left input's side, right input's side).
//  - A join is a SortMergeJoin when the smaller input has more than half as many pages as the
//    buffer has, otherwise a ScanJoin.  The SortMergeJoin uses the first equality check (the
//    final predicate still checks all of them); with none, it gets a constant pair, so that the
//    merge is a cross product.  A ScanJoin gets every equality check (none: one hash bucket).
//  - Every op that runs writes one line to physical.txt, indented by its depth.
//
// Stage 2 additions (see PROMPTS.md):
//
//  - Every op records what its output is sorted on with setSortAtt () on its outputSpec, the
//    table it returns ("none" if nothing); a base table's comes from the catalog, prefixed with
//    the alias by alias ().
//  - A scan's output keeps the input's order, so it is sorted on the input's sort attribute if
//    that attribute is projected.  (A B+-tree read page by page is not in key order: none.)
//  - A join uses a MergeJoin when one of its equality checks (l, r) has l and r bare
//    identifiers equal to the left and right inputs' sort attributes (neither "none"); the first
//    such check in predicate order.  Otherwise the Stage 1 choice.
//  - A MergeJoin's or SortMergeJoin's output is sorted on l if l is projected, else on r if r
//    is, else none.  A ScanJoin's output keeps the order of the side it scans (the left when
//    leftPages >= rightPages, else the right): that side's sort attribute if projected, else
//    its equality partner if that is projected, else none.
//
// Stage 3 additions (see PROMPTS.md):
//
//  - A scan uses its B+-tree (a BPlusSelection over the range [low, high]) when the input is a
//    B+-tree and some top-level predicate is ==, < or > between an identifier that is the tree's
//    (aliased) attribute and an expression with no identifiers.  Each such predicate gives a
//    bound (== both); low is the largest low, high the smallest high, and a missing end is the
//    extreme of the attribute's type (INT_MIN / INT_MAX; the lowest / largest double; "" / a
//    string of \x7f, the largest ASCII character).  The constant is computed by compiling it over
//    an empty record, and the bounds have the tree attribute's type.  The range is inclusive, so
//    the whole predicate is still applied by the BPlusSelection.  The output is not sorted.
//  - A scan under a join is folded into the join unless it uses its B+-tree, in which case it
//    runs (BPlusSelection into its temporary table).
//  - Every op writes its line when it finishes, indented by its depth; a folded scan's line is
//    written by the join at depth + 1, just before the join's own line.

// ---------------------------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------------------------

namespace {

	// the number of records in each table produced by an op, so that a parent can report the
	// size of an input without counting it again.  Keyed by table name (tempTableN is unique)
	map <string, long> recordCounts;

	// all of the predicates, joined with &&; bool[true] if there are none
	string andAll (vector <ExprTreePtr> &preds) {
		if (preds.size () == 0)
			return "bool[true]";
		string res = preds[0]->toString ();
		for (size_t i = 1; i < preds.size (); i++)
			res = "&& (" + res + ", " + preds[i]->toString () + ")";
		return res;
	}

	// one projection per attribute of the output table, in schema order
	vector <string> projectionsFor (MyDB_TablePtr outputSpec) {
		vector <string> res;
		for (auto &att : outputSpec->getSchema ()->getAtts ())
			res.push_back ("[" + att.first + "]");
		return res;
	}

	// the names (alias_att) of every identifier in the expression
	void idsIn (ExprTreePtr e, set <string> &into) {
		if (e == nullptr)
			return;
		if (e->isId ()) {
			into.insert (e->getId ());
			return;
		}
		idsIn (e->getLHS (), into);
		idsIn (e->getRHS (), into);
		idsIn (e->getChild (), into);
	}

	// true if ids is not empty and every one of them is in atts
	bool allIn (set <string> &ids, set <string> &atts) {
		if (ids.size () == 0)
			return false;
		for (auto &id : ids)
			if (atts.count (id) == 0)
				return false;
		return true;
	}

	set <string> attNames (MyDB_TablePtr table) {
		set <string> res;
		for (auto &att : table->getSchema ()->getAtts ())
			res.insert (att.first);
		return res;
	}

	long countRecords (MyDB_TableReaderWriterPtr rw) {
		long n = 0;
		MyDB_RecordPtr rec = rw->getEmptyRecord ();
		MyDB_RecordIteratorAltPtr it = rw->getIteratorAlt ();
		while (it->advance ()) {
			it->getCurrent (rec);
			n++;
		}
		return n;
	}

	string predText (vector <ExprTreePtr> &preds) {
		return preds.size () == 0 ? "no predicate" : "predicate " + andAll (preds);
	}

	// what a table is sorted on, or "none".  A B+-tree is read page by page here (Stage 2), which
	// is not key order
	string sortAttOf (MyDB_TablePtr table) {
		if (table->getFileType () == "bplustree" || table->getSortAtt () == "")
			return "none";
		return table->getSortAtt ();
	}

	string sortText (string sortAtt) {
		return sortAtt == "none" ? "not sorted" : "sorted on " + sortAtt;
	}

	string sortText (MyDB_TablePtr table) {
		return sortText (sortAttOf (table));
	}

	bool inSchema (string att, MyDB_TablePtr table) {
		return att != "" && attNames (table).count (att) > 0;
	}

	// an equality check: the expression over the left input, the one over the right input
	struct EqCheck {
		ExprTreePtr l, r;
	};

	// the range of a B+-tree scan, if the scan can use its B+-tree
	struct TreeRange {
		bool usable = false;
		MyDB_AttValPtr low, high;
		string text;
	};

	bool hasIds (ExprTreePtr e) {
		set <string> ids;
		idsIn (e, ids);
		return ids.size () > 0;
	}

	TreeRange treeRangeFor (MyDB_TablePtr inputSpec, vector <ExprTreePtr> &preds) {

		TreeRange res;
		if (inputSpec->getFileType () != "bplustree")
			return res;
		string treeAtt = inputSpec->getSortAtt ();
		MyDB_AttTypePtr type = inputSpec->getSchema ()->getAttByName (treeAtt).second;
		if (type == nullptr)
			return res;
		int kind = type->promotableToInt () ? 0 : (type->promotableToDouble () ? 1 : 2);

		long long iLow = INT_MIN, iHigh = INT_MAX;
		double dLow = numeric_limits <double> :: lowest (), dHigh = numeric_limits <double> :: max ();
		string sLow = "", sHigh = string (8, '\x7f');

		// constants are computed over an empty record of the table
		MyDB_RecordPtr rec = make_shared <MyDB_Record> (inputSpec->getSchema ());

		for (auto &p : preds) {
			if (!(p->isEq () || p->isLTGT ()))
				continue;
			ExprTreePtr att, constant;
			bool attOnLeft;
			if (p->getLHS ()->isId () && p->getLHS ()->getId () == treeAtt && !hasIds (p->getRHS ())) {
				att = p->getLHS (); constant = p->getRHS (); attOnLeft = true;
			} else if (p->getRHS ()->isId () && p->getRHS ()->getId () == treeAtt && !hasIds (p->getLHS ())) {
				att = p->getRHS (); constant = p->getLHS (); attOnLeft = false;
			} else {
				continue;
			}

			// which ends this predicate bounds: att == c both; att > c (c < att) low; att < c (c > att) high
			bool isLow = p->isEq () || (p->kind () == GT_OP) == attOnLeft;
			bool isHigh = p->isEq () || (p->kind () == LT_OP) == attOnLeft;

			MyDB_AttValPtr val = rec->compileComputation (constant->toString ()) ();
			res.usable = true;
			if (kind == 0) {
				long long v = val->toInt ();
				if (isLow) iLow = max (iLow, v);
				if (isHigh) iHigh = min (iHigh, v);
			} else if (kind == 1) {
				double v = val->toDouble ();
				if (isLow) dLow = max (dLow, v);
				if (isHigh) dHigh = min (dHigh, v);
			} else {
				string v = val->toString ();
				if (isLow) sLow = max (sLow, v);
				if (isHigh) sHigh = min (sHigh, v);
			}
		}
		if (!res.usable)
			return res;

		if (kind == 0) {
			auto lo = make_shared <MyDB_IntAttVal> (); lo->set ((int) iLow);
			auto hi = make_shared <MyDB_IntAttVal> (); hi->set ((int) iHigh);
			res.low = lo; res.high = hi;
			res.text = "[" + to_string (iLow) + ", " + to_string (iHigh) + "]";
		} else if (kind == 1) {
			auto lo = make_shared <MyDB_DoubleAttVal> (); lo->set (dLow);
			auto hi = make_shared <MyDB_DoubleAttVal> (); hi->set (dHigh);
			res.low = lo; res.high = hi;
			ostringstream o;
			o << "[" << dLow << ", " << dHigh << "]";
			res.text = o.str ();
		} else {
			auto lo = make_shared <MyDB_StringAttVal> (); lo->set (sLow);
			auto hi = make_shared <MyDB_StringAttVal> (); hi->set (sHigh);
			res.low = lo; res.high = hi;
			res.text = "[\"" + sLow + "\", " + (sHigh == string (8, '\x7f') ? string ("(largest string)") : "\"" + sHigh + "\"") + "]";
		}
		return res;
	}

	// one input of a join, ready to be handed to a ScanJoin or a SortMergeJoin
	struct JoinInput {
		MyDB_TableReaderWriterPtr rw;
		bool isTemp = false;
		string selectionPred = "bool[true]";
		string sortAtt = "none";
		set <string> atts;
		string desc;
		string foldedLine;	// for a folded scan: its line in the physical plan
	};

	JoinInput prepareInput (LogicalOpPtr op, ExecContext &ctx, int depth) {

		JoinInput in;
		LogicalTableScan *scan = op->toTableScan ();

		// a scan that does not use a B+-tree is folded into the join: read the stored table
		// through the aliased table, and apply the scan's predicates while reading
		if (scan != nullptr && !treeRangeFor (scan->getInputTable (), scan->getPredicates ()).usable) {
			MyDB_TablePtr aliased = scan->getInputTable ();
			in.rw = make_shared <MyDB_TableReaderWriter> (aliased, ctx.bufferMgr);
			in.isTemp = false;
			in.selectionPred = andAll (scan->getPredicates ());
			in.atts = attNames (aliased);
			in.sortAtt = sortAttOf (aliased);
			in.desc = "scan of " + aliased->getName () + " (" + sortText (aliased) + ") folded into the join, "
				+ predText (scan->getPredicates ());
			in.foldedLine = "TABLE SCAN of " + aliased->getName () + " (" + sortText (aliased) + ", "
				+ to_string (in.rw->getNumPages ()) + " pages), " + predText (scan->getPredicates ())
				+ ": folded into the join above (not run on its own; the join reads " + aliased->getName ()
				+ " and applies the predicate as it reads)";
			return in;
		}

		// otherwise run it
		in.rw = op->execute (ctx, depth + 1);
		in.isTemp = !op->returnedBaseTable;
		in.atts = attNames (in.rw->getTable ());
		in.sortAtt = sortAttOf (in.rw->getTable ());
		string name = in.rw->getTable ()->getName ();
		string count = recordCounts.count (name) ? to_string (recordCounts[name]) : "?";
		if (scan != nullptr) {
			in.desc = "scan of " + scan->getInputTableName () + " (" + sortText (scan->getInputTable ())
				+ ") run on its own with its B+-tree, " + predText (scan->getPredicates ()) + " -> " + name + ": "
				+ count + " records, " + sortText (in.sortAtt);
		} else {
			in.desc = "output of the join below -> " + name + ": " + count + " records, " + sortText (in.sortAtt);
		}
		return in;
	}
}

// ---------------------------------------------------------------------------------------------
// the scan
// ---------------------------------------------------------------------------------------------

// runs the scan.  Stage 1: a RegularSelection over the input table.  Stage 2: the output
// knows what it is sorted on, if anything.  Stage 3: a B+-tree whose attribute is bounded
// by the predicates is read over that range only (a BPlusSelection)
MyDB_TableReaderWriterPtr LogicalTableScan :: execute (ExecContext &ctx, int depth) {

	MyDB_TableReaderWriterPtr output = make_shared <MyDB_TableReaderWriter> (outputSpec, ctx.bufferMgr);

	// a B+-tree read over the range that the predicates allow
	TreeRange range = treeRangeFor (inputSpec, selectionPred);
	if (range.usable) {
		MyDB_BPlusTreeReaderWriterPtr input = make_shared <MyDB_BPlusTreeReaderWriter> (inputSpec->getSortAtt (),
			inputSpec, ctx.bufferMgr);
		BPlusSelection op (input, output, range.low, range.high, andAll (selectionPred), projectionsFor (outputSpec));
		op.run ();
		outputSpec->setSortAtt ("none");

		long n = countRecords (output);
		recordCounts[outputSpec->getName ()] = n;
		ctx.line (depth) << "B+-TREE SCAN of " << inputSpec->getName () << " on " << inputSpec->getSortAtt ()
			<< " (" << input->getNumPages () << " pages), range " << range.text << ", " << predText (selectionPred)
			<< ", " << outputSpec->getSchema ()->getAtts ().size () << " attributes kept -> "
			<< outputSpec->getName () << ": " << n << " records, not sorted\n";
		returnedBaseTable = false;
		return output;
	}

	// otherwise the stored table, read through the aliased table so the attribute names match
	MyDB_TableReaderWriterPtr input = make_shared <MyDB_TableReaderWriter> (inputSpec, ctx.bufferMgr);
	RegularSelection op (input, output, andAll (selectionPred), projectionsFor (outputSpec));
	op.run ();

	// the output is in the input's order: sorted on the input's sort attribute if it is kept
	string inSort = sortAttOf (inputSpec);
	outputSpec->setSortAtt (inSchema (inSort, outputSpec) ? inSort : "none");

	long n = countRecords (output);
	recordCounts[outputSpec->getName ()] = n;
	ctx.line (depth) << "TABLE SCAN of " << inputSpec->getName () << " (" << sortText (inputSpec) << ", "
		<< input->getNumPages () << " pages), " << predText (selectionPred) << ", "
		<< outputSpec->getSchema ()->getAtts ().size () << " attributes kept -> "
		<< outputSpec->getName () << ": " << n << " records, " << sortText (outputSpec) << "\n";

	returnedBaseTable = false;
	return output;
}

// ---------------------------------------------------------------------------------------------
// the join
// ---------------------------------------------------------------------------------------------

// runs the join.  Stage 1: run the two inputs, then a ScanJoin, or a SortMergeJoin if the
// smaller input takes up more than half of the buffer.  Stage 2: a MergeJoin when both
// inputs are already sorted on the join attributes, and the output knows what it is sorted
// on.  Kill the temporary tables that you are done with
MyDB_TableReaderWriterPtr LogicalJoin :: execute (ExecContext &ctx, int depth) {

	JoinInput left = prepareInput (leftInputOp, ctx, depth);
	JoinInput right = prepareInput (rightInputOp, ctx, depth);

	// find the equality checks, each ordered (left side, right side)
	vector <pair <string, string>> equalityChecks;
	vector <EqCheck> eqExprs;
	for (auto &p : outputSelectionPredicate) {
		if (!p->isEq ())
			continue;
		set <string> lhsIds, rhsIds;
		idsIn (p->getLHS (), lhsIds);
		idsIn (p->getRHS (), rhsIds);
		if (allIn (lhsIds, left.atts) && allIn (rhsIds, right.atts))
			eqExprs.push_back (EqCheck {p->getLHS (), p->getRHS ()});
		else if (allIn (lhsIds, right.atts) && allIn (rhsIds, left.atts))
			eqExprs.push_back (EqCheck {p->getRHS (), p->getLHS ()});
	}
	for (auto &e : eqExprs)
		equalityChecks.push_back (make_pair (e.l->toString (), e.r->toString ()));

	// the first equality check over the two inputs' sort attributes, if any: a merge join
	int mergeOn = -1;
	if (left.sortAtt != "none" && right.sortAtt != "none") {
		for (size_t i = 0; i < eqExprs.size () && mergeOn == -1; i++)
			if (eqExprs[i].l->isId () && eqExprs[i].r->isId () &&
				eqExprs[i].l->getId () == left.sortAtt && eqExprs[i].r->getId () == right.sortAtt)
				mergeOn = (int) i;
	}

	string finalPred = andAll (outputSelectionPredicate);
	vector <string> projections = projectionsFor (outputSpec);
	MyDB_TableReaderWriterPtr output = make_shared <MyDB_TableReaderWriter> (outputSpec, ctx.bufferMgr);

	// pick the algorithm: sort-merge if the smaller input is more than half of the buffer
	long leftPages = left.rw->getNumPages ();
	long rightPages = right.rw->getNumPages ();
	long bufferPages = (long) ctx.bufferMgr->getNumPages ();
	bool merge = mergeOn != -1;
	bool sortMerge = !merge && 2 * min (leftPages, rightPages) > bufferPages;

	// what the output is sorted on, given the equality pair the output is in merge order on
	auto sortedOnPair = [&] (EqCheck &e) -> string {
		if (e.l->isId () && inSchema (e.l->getId (), outputSpec))
			return e.l->getId ();
		if (e.r->isId () && inSchema (e.r->getId (), outputSpec))
			return e.r->getId ();
		return "none";
	};
	string outSort = "none";

	string onText;
	if (merge) {
		MergeJoin op (left.rw, right.rw, output, finalPred, projections, equalityChecks[mergeOn],
			left.selectionPred, right.selectionPred);
		op.run ();
		outSort = sortedOnPair (eqExprs[mergeOn]);
		onText = "on " + equalityChecks[mergeOn].first + " = " + equalityChecks[mergeOn].second;
		if (equalityChecks.size () > 1)
			onText += " (other equality checks, applied by the predicate:";
		for (size_t i = 0; i < equalityChecks.size (); i++)
			if ((int) i != mergeOn)
				onText += " " + equalityChecks[i].first + " = " + equalityChecks[i].second;
		if (equalityChecks.size () > 1)
			onText += ")";
	} else if (sortMerge) {
		pair <string, string> check = equalityChecks.size () > 0 ? equalityChecks[0] :
			make_pair (string ("int[0]"), string ("int[0]"));
		SortMergeJoin op (left.rw, right.rw, output, finalPred, projections, check,
			left.selectionPred, right.selectionPred);
		op.run ();
		if (eqExprs.size () > 0)
			outSort = sortedOnPair (eqExprs[0]);
		onText = equalityChecks.size () > 0 ? "on " + check.first + " = " + check.second :
			"on nothing (no equality check: cross product)";
		if (equalityChecks.size () > 1)
			onText += " (other equality checks, applied by the predicate:";
		for (size_t i = 1; i < equalityChecks.size (); i++)
			onText += " " + equalityChecks[i].first + " = " + equalityChecks[i].second;
		if (equalityChecks.size () > 1)
			onText += ")";
	} else {
		ScanJoin op (left.rw, right.rw, output, finalPred, projections, equalityChecks,
			left.selectionPred, right.selectionPred);
		op.run ();

		// the output keeps the order of the scanned side
		bool scanLeft = leftPages >= rightPages;
		string s = scanLeft ? left.sortAtt : right.sortAtt;
		if (s != "none") {
			if (inSchema (s, outputSpec)) {
				outSort = s;
			} else {
				for (auto &e : eqExprs) {
					ExprTreePtr mine = scanLeft ? e.l : e.r;
					ExprTreePtr partner = scanLeft ? e.r : e.l;
					if (mine->isId () && mine->getId () == s && partner->isId () && inSchema (partner->getId (), outputSpec)) {
						outSort = partner->getId ();
						break;
					}
				}
			}
		}
		if (equalityChecks.size () == 0) {
			onText = "on nothing (no equality check: one hash bucket)";
		} else {
			onText = "on";
			for (size_t i = 0; i < equalityChecks.size (); i++)
				onText += (i > 0 ? " and " : " ") + equalityChecks[i].first + " = " + equalityChecks[i].second;
		}
	}

	// done with the inputs
	if (left.isTemp)
		ctx.bufferMgr->killTable (left.rw->getTable ());
	if (right.isTemp)
		ctx.bufferMgr->killTable (right.rw->getTable ());

	outputSpec->setSortAtt (outSort);

	long n = countRecords (output);
	recordCounts[outputSpec->getName ()] = n;
	if (left.foldedLine != "")
		ctx.line (depth + 1) << left.foldedLine << "\n";
	if (right.foldedLine != "")
		ctx.line (depth + 1) << right.foldedLine << "\n";
	ctx.line (depth) << "(left input: " << left.desc << ") (right input: " << right.desc << ") "
		<< (merge ? "MERGE JOIN " : (sortMerge ? "SORT MERGE JOIN " : "SCAN JOIN ")) << onText << ", "
		<< (outputSelectionPredicate.size () == 0 ? string ("no predicate") : "predicate " + finalPred)
		<< " -> " << outputSpec->getName () << ": " << n << " records, " << sortText (outSort) << " (inputs: "
		<< leftPages << " and " << rightPages << " pages, buffer " << bufferPages << " pages)\n";

	returnedBaseTable = false;
	return output;
}

#endif
