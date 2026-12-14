#ifndef EXECUTE_CC
#define EXECUTE_CC

#include "ParserTypes.h"
#include "Aggregate.h"
#include "RegularSelection.h"
#include <iomanip>
#include <sstream>

// SFWQuery :: execute: runs an optimized plan to completion.  This file is given to students
// as is; the work of A8 is in MyDB_LogicalOps.cc (the ops' execute methods).
//
// The steps are: run the plan (a tree of LogicalTableScans and LogicalJoins) to get a table
// holding every attribute the SELECT clause needs; if the query aggregates, run an Aggregate
// over that table (with the SUMs and AVGs pulled out of the SELECT expressions and replaced
// by references to the Aggregate's output attributes); then run a RegularSelection that
// computes the SELECT expressions from whichever table that leaves; print the first rows and
// the row count and hash; and kill every temporary table.

// ---------------------------------------------------------------------------------------------
// pulling the aggregates out of the SELECT clause
// ---------------------------------------------------------------------------------------------

// Recurses into extractFromMe looking for SUM and AVG.  Each one found is replaced by a
// reference to an attribute that the Aggregate will produce, and (generated attribute name;
// aggregate type; the computation aggregated) is added to intoMe.  Returns the replacement
// node if extractFromMe itself was an aggregate, else nullptr
static int counter = 0;
static ExprTreePtr recurse (ExprTreePtr extractFromMe, vector <pair <string, pair <MyDB_AggType, string>>> &intoMe) {

	if (extractFromMe->isSum () || extractFromMe->isAvg ()) {
		string toCompute = extractFromMe->getChild ()->toString ();
		string attName = (extractFromMe->isSum () ? "sum_" : "avg_") + to_string (counter);
		counter++;
		intoMe.push_back (make_pair ("agg_" + attName, make_pair (extractFromMe->isSum () ? MyDB_AggType :: SUM : MyDB_AggType :: AVG, toCompute)));
		return make_shared <Identifier> ("agg", attName);
	}
	if (extractFromMe->getLHS () != nullptr) {
		auto res = recurse (extractFromMe->getLHS (), intoMe);
		if (res != nullptr)
			extractFromMe->setLHS (res);
	}
	if (extractFromMe->getRHS () != nullptr) {
		auto res = recurse (extractFromMe->getRHS (), intoMe);
		if (res != nullptr)
			extractFromMe->setRHS (res);
	}
	if (extractFromMe->getChild () != nullptr) {
		auto res = recurse (extractFromMe->getChild (), intoMe);
		if (res != nullptr)
			extractFromMe->setChild (res);
	}
	return nullptr;
}

static vector <pair <string, pair <MyDB_AggType, string>>> getAllAggs (vector <ExprTreePtr> &fromMe) {
	vector <pair <string, pair <MyDB_AggType, string>>> retVal;
	for (auto &a : fromMe) {
		auto res = recurse (a, retVal);
		if (res != nullptr)
			a = res;
	}
	return retVal;
}

// ---------------------------------------------------------------------------------------------
// hashing the answer
// ---------------------------------------------------------------------------------------------

// The hash of a row is built from its attributes, in order, and the hash of the answer is the
// XOR of the hashes of its rows, so that the order of the rows (which depends on the plan) does
// not matter.  A double enters the hash rounded to four significant digits, so that two correct
// plans that add the same numbers in a different order agree.  Everything is hashed as text,
// with FNV-1a, so that the hash is the same on every machine (std :: hash is not)
static size_t fnv (string s, size_t h) {
	for (unsigned char c : s) {
		h ^= c;
		h *= 1099511628211ULL;
	}
	h ^= 0xff;
	h *= 1099511628211ULL;
	return h;
}

static size_t hashRow (MyDB_RecordPtr rec, vector <int> &kind) {
	size_t h = 1469598103934665603ULL;
	for (int i = 0; i < (int) kind.size (); i++) {
		ostringstream o;
		if (kind[i] == 0)
			o << rec->getAtt (i)->toInt ();
		else if (kind[i] == 1)
			o << setprecision (4) << rec->getAtt (i)->toDouble ();
		else
			o << rec->getAtt (i)->toString ();
		h = fnv (o.str (), h);
	}
	return h;
}

// ---------------------------------------------------------------------------------------------
// the query
// ---------------------------------------------------------------------------------------------

SFWQuery :: Result SFWQuery :: execute (ExecContext &ctx, LogicalOpPtr plan) {

	Result result;

	// run the plan
	MyDB_TableReaderWriterPtr res = plan->execute (ctx, 0);
	if (res == nullptr) {
		cout << "The plan was not executed: execute () returned nullptr.\n";
		return result;
	}
	bool resIsTemp = !plan->returnedBaseTable;

	// the aggregation, if there is one
	vector <ExprTreePtr> toSelect = valuesToSelect;
	vector <pair <string, pair <MyDB_AggType, string>>> aggs = getAllAggs (toSelect);
	if (aggs.size () > 0 || groupingClauses.size () > 0) {

		vector <string> groupings;
		vector <pair <MyDB_AggType, string>> aggsToCompute;
		MyDB_SchemaPtr mySchemaOut = make_shared <MyDB_Schema> ();
		MyDB_RecordPtr rec = res->getEmptyRecord ();

		// the grouping attributes come first in the Aggregate's output
		for (auto &a : groupingClauses) {
			string code = a->toString ();
			MyDB_AttTypePtr type = rec->getType (code);
			groupings.push_back (code);
			if (a->isId ()) {
				mySchemaOut->appendAtt (make_pair (a->getId (), type));
			} else {
				mySchemaOut->appendAtt (make_pair ("att" + to_string (counter) + "_", type));
				counter++;
			}
		}

		// then the aggregates
		for (auto &a : aggs) {
			MyDB_AttTypePtr type = rec->getType (a.second.second);
			if (a.second.first == MyDB_AggType :: AVG)
				type = make_shared <MyDB_DoubleAttType> ();
			mySchemaOut->appendAtt (make_pair (a.first, type));
			aggsToCompute.push_back (make_pair (a.second.first, a.second.second));
		}

		MyDB_TablePtr aggTable = make_shared <MyDB_Table> ("aggOut", ctx.tempDir + "/aggOut.bin", mySchemaOut);
		MyDB_TableReaderWriterPtr aggTableOut = make_shared <MyDB_TableReaderWriter> (aggTable, ctx.bufferMgr);
		Aggregate myAgg (res, aggTableOut, aggsToCompute, groupings, "bool[true]");
		myAgg.run ();
		if (resIsTemp)
			ctx.bufferMgr->killTable (res->getTable ());
		res = aggTableOut;
		resIsTemp = true;

		long groups = 0;
		{
			MyDB_RecordPtr rec = aggTableOut->getEmptyRecord ();
			MyDB_RecordIteratorAltPtr it = aggTableOut->getIteratorAlt ();
			while (it->advance ()) { it->getCurrent (rec); groups++; }
		}
		ctx.line (0) << "AGGREGATE (hash-based), " << groupings.size () << " grouping attribute" << (groupings.size () == 1 ? "" : "s")
			<< ", " << aggs.size () << " aggregate" << (aggs.size () == 1 ? "" : "s") << " -> aggOut: " << groups << " groups\n";
	}

	// the final projection: compute every SELECT expression
	MyDB_SchemaPtr mySchemaOut = make_shared <MyDB_Schema> ();
	MyDB_RecordPtr rec = res->getEmptyRecord ();
	vector <string> projections;
	vector <int> widths;
	vector <int> kind;	// per output attribute: 0 int, 1 double, 2 string
	cout << "|";
	for (auto &a : toSelect) {
		string code = a->toString ();
		MyDB_AttTypePtr type = rec->getType (code);
		projections.push_back (code);
		kind.push_back (type->promotableToInt () ? 0 : (type->promotableToDouble () ? 1 : 2));
		string temp;
		if (a->isId ()) {
			mySchemaOut->appendAtt (make_pair (a->getId (), type));
			temp = a->getId ();
		} else {
			temp = "att_temp" + to_string (counter);
			mySchemaOut->appendAtt (make_pair (temp, type));
			counter++;
		}
		for (int i = 0; true; i++) {
			if (temp[i] == '_') {
				temp[i] = '.';
				break;
			}
		}
		cout << temp;
		if (temp.size () < 18) {
			widths.push_back (18);
			for (int i = temp.size (); i < 18; i++)
				cout << " ";
		} else {
			widths.push_back (temp.size ());
		}
		cout << "|";
	}
	cout << "\n";

	MyDB_TablePtr outTable = make_shared <MyDB_Table> ("out", ctx.tempDir + "/out.bin", mySchemaOut);
	MyDB_TableReaderWriterPtr tableOut = make_shared <MyDB_TableReaderWriter> (outTable, ctx.bufferMgr);
	RegularSelection temp (res, tableOut, "bool[true]", projections);
	temp.run ();
	if (resIsTemp)
		ctx.bufferMgr->killTable (res->getTable ());

	// print the first 50 rows, count them all, and hash them all
	{
		MyDB_RecordPtr tempRec = tableOut->getEmptyRecord ();
		MyDB_RecordIteratorAltPtr myIter = tableOut->getIteratorAlt ();
		while (myIter->advance ()) {
			myIter->getCurrent (tempRec);
			result.numRows++;
			if (result.numRows <= 50)
				tempRec->prettyPrint (widths);
			result.hash ^= hashRow (tempRec, kind);
		}
	}
	ctx.line (0) << "PROJECT " << projections.size () << " expressions -> out: " << result.numRows << " records\n";
	ctx.bufferMgr->killTable (tableOut->getTable ());
	return result;
}

#endif
