#ifndef SFW_QUERY_CC
#define SFW_QUERY_CC

#include "ParserTypes.h"
#include <map>
#include <set>

// The A7 optimizer (my solution): exhaustive enumeration with memoization.

/*********************************************************************************************/
/** Design decisions (the running record a Stage 1 prompt is supposed to produce)            **/
/**                                                                                          **/
/** T, the set of tables: map <string, MyDB_TablePtr> keyed by ALIAS, holding the aliased    **/
/**   table (MyDB_Table :: alias ()), so that a table used twice is two entries whose        **/
/**   attributes have different names.                                                       **/
/** C, the CNF: vector <ExprTreePtr>, in query order: every ON condition in the order the    **/
/**   JOINs appear, then the WHERE clause (SFWQuery :: getAllPredicates ()).  The order is   **/
/**   kept whenever the list is split, because MyDB_Stats :: costJoin uses the first equality**/
/**   it finds as the join predicate.                                                        **/
/** "refers only to the left": a disjunction goes left if referencesTable () is true for     **/
/**   some left alias and no right alias; right likewise; otherwise it stays at the join.    **/
/**   A disjunction that refers to no table at all (WHERE 1 < 2) also stays at the join, so   **/
/**   that it is applied at the root and never travels down one side or the other; where it  **/
/**   went would otherwise depend on the split, which memoization cannot tolerate.           **/
/** A, the attributes needed: the output MyDB_Table's schema.  At the top, every attribute   **/
/**   of every table that SELECT or GROUP BY refers to (referencesAtt ()); below a join, the **/
/**   parent's A restricted to this side's tables, plus whatever the join's own predicates   **/
/**   refer to.  Attribute names in schemas are alias_attName.                                **/
/** getStats: a scan's stats are MyDB_Stats (aliasedTable).costSelection (C); a join's are   **/
/**   left->getStats ()->costJoin (topCNF, right->getStats ()).                              **/
/** allSubsets (T): every bit pattern from 1 to 2^|T| - 2 over the aliases in map order; the **/
/**   empty set and T itself are skipped.  Both orders of a split are visited (the cost is   **/
/**   symmetric, so this is redundant but harmless).                                         **/
/** The return value: the LogicalOp (which carries its stats) and the cost, the sum of the   **/
/**   tuple counts of every op in the plan.                                                  **/
/** Output tables: named tempTableN, file tempTableLocN, N from a counter.                   **/
/** No WHERE clause: C is empty; a selection with no predicates costs nothing.  Two tables   **/
/**   with no predicate between them: costJoin handles it as a cross product.                **/
/** Memoization (Stage 3): results are cached by the set of aliases, in a memo table that is  **/
/**   emptied for every query.  The op returned for a set of tables S carries its predicates  **/
/**   and its output schema, so the key is only sound if every call for S asks for the same   **/
/**   predicates and attributes.  It does: the predicates for S are the query's disjunctions **/
/**   that refer only to tables in S, and the attributes are atts (S) intersected with the    **/
/**   top-level A plus the attributes of every disjunction that mentions a table in S and a   **/
/**   table outside S; neither depends on where in the recursion S came up.                   **/
/*********************************************************************************************/

static long numCalls = 0;
long SFWQuery :: getNumCalls () {return numCalls;}
void SFWQuery :: resetNumCalls () {numCalls = 0;}

// the memo table: key = the aliases, in map (sorted) order
static map <string, pair <LogicalOpPtr, double>> memo;
static string memoKey (map <string, MyDB_TablePtr> &allTables) {
	string key;
	for (auto &a : allTables)
		key += a.first + ",";
	return key;
}

// splits the list of tables in half depending upon the bitstring which
static pair <map <string, MyDB_TablePtr>, map <string, MyDB_TablePtr>> split (map <string, MyDB_TablePtr> &input, unsigned which) {

	map <string, MyDB_TablePtr> first;
	map <string, MyDB_TablePtr> second;

	if (which + 1 >= (((unsigned) 1) << (unsigned) input.size ()))
		return make_pair (first, second);

	unsigned i = 0;
	for (auto &a: input) {
		unsigned mask = ((unsigned) 1) << i;
		if (which & mask) {
			first[a.first] = a.second;
		} else {
			second[a.first] = a.second;
		}
		i++;
	}
	return make_pair (first, second);
}

// builds and optimizes a logical query plan for a SFW query, returning the logical query plan
pair <LogicalOpPtr, double> SFWQuery :: optimizeQueryPlan (map <string, MyDB_TablePtr> &allTables) {

	// a fresh memo table for every query
	memo.clear ();

	// set up the set of tables used, keyed by alias, each one aliased
	map <string, MyDB_TablePtr> allTablesOut;
	for (auto &a : tablesToProcess) {
		allTablesOut[a.second] = allTables[a.first]->alias (a.second);
	}

	// get the output schema: every attribute that the SELECT or the GROUP BY clause refers to
	MyDB_SchemaPtr totSchema = make_shared <MyDB_Schema> ();
	for (auto &c: allTablesOut) {
		for (auto &b: allTables[c.second->getName ()]->getSchema ()->getAtts ()) {
			bool needIt = false;
			for (auto &a: valuesToSelect) {
				if (a->referencesAtt (c.first, b.first)) {
					needIt = true;
					break;
				}
			}
			for (auto &a: groupingClauses) {
				if (a->referencesAtt (c.first, b.first)) {
					needIt = true;
					break;
				}
			}
			if (needIt) {
				totSchema->getAtts ().push_back (make_pair (c.first + "_" + b.first, b.second));
			}
		}
	}

	// the predicates, in query order
	vector <ExprTreePtr> allPreds = getAllPredicates ();
	return optimizeQueryPlan (allTablesOut, totSchema, allPreds);
}

// returns the un-aliased attribute name: "l_l_shipdate" with alias "l" is "l_shipdate"
static string stripAlias (string aliasedAtt, string alias) {
	return aliasedAtt.substr (alias.size () + 1);
}

// builds and optimizes a logical query plan for a SFW query, returning the logical query plan
static int name = 0;
pair <LogicalOpPtr, double> SFWQuery :: optimizeQueryPlan (map <string, MyDB_TablePtr> &allTables,
	MyDB_SchemaPtr totSchema, vector <ExprTreePtr> &allDisjunctions) {

	// Stage 3: have we been here before?
	string key;
	if (memoize) {
		key = memoKey (allTables);
		if (memo.count (key) > 0)
			return memo[key];
	}
	numCalls++;

	// this is the output query plan
	LogicalOpPtr res = nullptr;

	// get the output table
	MyDB_TablePtr outTable = make_shared <MyDB_Table> ("tempTable" + std::to_string (name),
		"tempTableLoc" + std::to_string (name), totSchema);
	name++;

	if (allTables.size () == 1) {

		// next get the input table (already aliased)
		auto it = allTables.begin();
		MyDB_TablePtr inTable = it->second;

		// and get the out stats
		MyDB_Stats outStats (inTable);
		MyDB_StatsPtr finalStats = outStats.costSelection (allDisjunctions);

		// this is the query result!!
		res = make_shared <LogicalTableScan> (inTable, outTable, finalStats, allDisjunctions);
		pair <LogicalOpPtr, double> ret = make_pair (res, finalStats->getTupleCount ());
		if (memoize)
			memo[key] = ret;
		return ret;
	}

	// we have at least one join
	double best = 9e99;
	for (unsigned i = 1; i < 999999999; i++) {

		// split in half
		pair <map <string, MyDB_TablePtr>, map <string, MyDB_TablePtr>> mySplit = split (allTables, i);
		map <string, MyDB_TablePtr> &allTablesL = mySplit.first;
		map <string, MyDB_TablePtr> &allTablesR = mySplit.second;
		if (allTablesL.size () == 0 && allTablesR.size () == 0) {
			break;
		}

		// find the various parts of the CNF
		vector <ExprTreePtr> leftCNF;
		vector <ExprTreePtr> rightCNF;
		vector <ExprTreePtr> topCNF;

		// loop through all of the disjunctions and break them apart
		for (auto &a: allDisjunctions) {
			bool inLeft = false;
			bool inRight = false;
			for (auto &b: allTablesL) {
				inLeft = a->referencesTable (b.first);
				if (inLeft)
					break;
			}
			for (auto &b: allTablesR) {
				inRight = a->referencesTable (b.first);
				if (inRight)
					break;
			}
			if (inLeft && inRight) {
				topCNF.push_back (a);
			} else if (inLeft) {
				leftCNF.push_back (a);
			} else if (inRight) {
				rightCNF.push_back (a);
			} else {
				// refers to no table at all: keep it here, at the top
				topCNF.push_back (a);
			}
		}

		// now get the left and right schemas for the two inputs: what the output needs from
		// this side, plus what the join's own predicates need from this side
		MyDB_SchemaPtr leftSchema = make_shared <MyDB_Schema> ();
		MyDB_SchemaPtr rightSchema = make_shared <MyDB_Schema> ();
		for (int side = 0; side < 2; side++) {
			map <string, MyDB_TablePtr> &tables = (side == 0) ? allTablesL : allTablesR;
			MyDB_SchemaPtr schema = (side == 0) ? leftSchema : rightSchema;
			for (auto &c: tables) {
				for (auto &b: c.second->getSchema ()->getAtts ()) {
					string plain = stripAlias (b.first, c.first);
					bool needIt = false;
					for (auto &a: totSchema->getAtts ()) {
						if (a.first == b.first) {
							needIt = true;
						}
					}
					for (auto &a: topCNF) {
						if (a->referencesAtt (c.first, plain)) {
							needIt = true;
						}
					}
					if (needIt) {
						schema->getAtts ().push_back (make_pair (b.first, b.second));
					}
				}
			}
		}

		// and it's time to build the query plan
		auto left = optimizeQueryPlan (allTablesL, leftSchema, leftCNF);
		auto right = optimizeQueryPlan (allTablesR, rightSchema, rightCNF);
		MyDB_StatsPtr finalStats = left.first->getStats ()->costJoin (topCNF, right.first->getStats ());

		if (finalStats->getTupleCount () + left.second + right.second < best) {
			best =  left.second + right.second + finalStats->getTupleCount ();
			res = make_shared <LogicalJoin> (left.first, right.first, outTable, topCNF, finalStats);
		}
	}

	pair <LogicalOpPtr, double> ret = make_pair (res, best);
	if (memoize)
		memo[key] = ret;
	return ret;
}

#endif
