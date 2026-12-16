#ifndef PLAN_CHECKER_CC
#define PLAN_CHECKER_CC

#include "ParserTypes.h"
#include <cmath>
#include <map>
#include <set>

// The A7 plan checker (my solution).  Not used by A8's driver, but kept so that the
// A7 test code still links if you want it.
//
// checkPlan () answers: is this plan a correct plan for this query, with correct statistics
// and the correct cost?  Five groups of checks; every violation is printed, and the answer
// is false if there was at least one.
//
//   (1) scans:      every (table, alias) in the FROM clause is scanned exactly once, by a scan
//                   whose input is that table aliased with that alias; nothing else is scanned
//   (2) predicates: every predicate of the query (ON conditions and WHERE, see
//                   getAllPredicates ()) is applied exactly once; nothing else is applied; and
//                   every table a predicate refers to is under the op that applies it
//   (3) schemas:    every op's output schema is exactly the set of attributes needed above it:
//                   at the root, what SELECT and GROUP BY refer to; below a join, what the
//                   parent needs from this side plus what the join's predicates refer to
//   (4) statistics: every op's stats (tuple count, and the distinct-value counts of its output
//                   attributes) are what MyDB_Stats computes from the op's inputs' recomputed
//                   stats and the op's predicates
//   (5) cost:       the ops' tuple counts sum to claimedCost
//
// Predicates are compared by their printed form (toString ()), not by pointer, so a plan built
// from copies of the query's expressions checks the same as one built from the originals.

namespace {

	// costs are sums of doubles computed in different orders, so compare with a tolerance;
	// relative 1e-9 is loose enough for that and tight enough to notice an off-by-one on
	// any cost below a billion
	bool close (double a, double b) {
		return a == b || fabs (a - b) <= 1e-9 * max (1.0, max (fabs (a), fabs (b)));
	}

	// the attributes (alias_att) of the aliased table
	set <string> attsOf (MyDB_TablePtr aliased) {
		set <string> res;
		for (auto &a : aliased->getSchema ()->getAtts ())
			res.insert (a.first);
		return res;
	}

	set <string> attsOf (MyDB_SchemaPtr s) {
		set <string> res;
		for (auto &a : s->getAtts ())
			res.insert (a.first);
		return res;
	}

	string show (const set <string> &s) {
		string res = "{";
		for (auto &a : s) res += (res.size () > 1 ? ", " : "") + a;
		return res + "}";
	}

	struct Checker {

		// the query
		vector <pair <string, string>> &tables;		// (table, alias)
		vector <ExprTreePtr> queryPreds;
		vector <ExprTreePtr> &select;
		vector <ExprTreePtr> &groupBy;
		map <string, MyDB_TablePtr> &allTables;

		// what we find in the plan
		map <string, int> scansPerAlias;		// alias -> number of scans of it
		map <string, int> predUses;			// predicate text -> number of ops applying it
		double tupleSum = 0;
		bool ok = true;

		Checker (vector <pair <string, string>> &t, vector <ExprTreePtr> p, vector <ExprTreePtr> &s,
			vector <ExprTreePtr> &g, map <string, MyDB_TablePtr> &a) :
			tables (t), queryPreds (p), select (s), groupBy (g), allTables (a) {}

		void fail (string msg) {
			cout << "checkPlan: " << msg << "\n";
			ok = false;
		}

		// the aliased table for an alias, or nullptr if the alias is not in the query
		MyDB_TablePtr aliased (string alias) {
			for (auto &t : tables)
				if (t.second == alias && allTables.count (t.first) > 0)
					return allTables[t.first]->alias (alias);
			return nullptr;
		}

		// which alias does this scan's input table correspond to?  (by its schema)
		string aliasOfScan (LogicalTableScan *scan) {
			set <string> have = attsOf (scan->getInputTable ());
			for (auto &t : tables) {
				if (t.first != scan->getInputTable ()->getName () || allTables.count (t.first) == 0)
					continue;
				if (attsOf (allTables[t.first]->alias (t.second)) == have)
					return t.second;
			}
			return "";
		}

		// the attributes (alias_att) that these predicates refer to, among the given aliases
		set <string> attsReferenced (vector <ExprTreePtr> &preds, const set <string> &aliases) {
			set <string> res;
			for (auto &alias : aliases) {
				MyDB_TablePtr t = aliased (alias);
				if (t == nullptr) continue;
				for (auto &att : allTables[t->getName ()]->getSchema ()->getAtts ())
					for (auto &p : preds)
						if (p->referencesAtt (alias, att.first))
							res.insert (alias + "_" + att.first);
			}
			return res;
		}

		// checks the subtree rooted at op, which must produce exactly the attributes in needed.
		// Returns the recomputed stats and fills in the set of aliases under op
		MyDB_StatsPtr check (LogicalOpPtr op, const set <string> &needed, set <string> &aliasesOut, string where) {

			if (op == nullptr) {
				fail (where + ": the plan has a null op");
				return make_shared <MyDB_Stats> ();
			}

			tupleSum += op->getStats ()->getTupleCount ();

			// (3) the output schema
			set <string> have = attsOf (op->getOutputTable ()->getSchema ());
			if (have != needed)
				fail (where + ": output schema is " + show (have) + " but what is needed above it is " + show (needed));
			if (have.size () != op->getOutputTable ()->getSchema ()->getAtts ().size ())
				fail (where + ": output schema lists an attribute twice");

			MyDB_StatsPtr recomputed;

			if (op->isTableScan ()) {

				LogicalTableScan *scan = op->toTableScan ();
				string alias = aliasOfScan (scan);
				if (alias == "") {
					fail (where + ": scans table " + scan->getInputTable ()->getName () + " with schema " +
						show (attsOf (scan->getInputTable ())) + ", which is no (table, alias) in the FROM clause");
					return make_shared <MyDB_Stats> ();
				}
				scansPerAlias[alias]++;
				aliasesOut.insert (alias);

				// (2) predicates
				for (auto &p : scan->getPredicates ()) {
					predUses[p->toString ()]++;
					for (auto &t : tables)
						if (t.second != alias && p->referencesTable (t.second))
							fail (where + ": applies " + p->toString () + ", which refers to " + t.second +
								", at the scan of " + alias);
				}

				// (4) stats
				MyDB_Stats base (aliased (alias));
				vector <ExprTreePtr> preds = scan->getPredicates ();
				recomputed = base.costSelection (preds);

			} else if (op->isJoin ()) {

				LogicalJoin *join = op->toJoin ();
				vector <ExprTreePtr> &preds = join->getPredicates ();

				// what the children must produce: what we need, plus what our predicates need,
				// restricted to each side's aliases.  We need the children's alias sets first
				set <string> leftAliases, rightAliases;
				collectAliases (join->getLeftInput (), leftAliases);
				collectAliases (join->getRightInput (), rightAliases);
				set <string> all = leftAliases;
				all.insert (rightAliases.begin (), rightAliases.end ());

				set <string> wanted = needed;
				set <string> fromPreds = attsReferenced (preds, all);
				wanted.insert (fromPreds.begin (), fromPreds.end ());
				set <string> leftNeeded, rightNeeded;
				for (auto &a : wanted) {
					for (auto &alias : leftAliases)
						if (a.compare (0, alias.size () + 1, alias + "_") == 0 && attsOf (aliased (alias)).count (a))
							leftNeeded.insert (a);
					for (auto &alias : rightAliases)
						if (a.compare (0, alias.size () + 1, alias + "_") == 0 && attsOf (aliased (alias)).count (a))
							rightNeeded.insert (a);
				}

				// (2) predicates
				for (auto &p : preds) {
					predUses[p->toString ()]++;
					for (auto &t : tables)
						if (all.count (t.second) == 0 && p->referencesTable (t.second))
							fail (where + ": applies " + p->toString () + ", which refers to " + t.second +
								", at a join whose inputs are " + show (all));
				}

				// recurse
				set <string> dummyL, dummyR;
				MyDB_StatsPtr left = check (join->getLeftInput (), leftNeeded, dummyL, where + ".left");
				MyDB_StatsPtr right = check (join->getRightInput (), rightNeeded, dummyR, where + ".right");
				aliasesOut.insert (all.begin (), all.end ());

				// (4) stats
				recomputed = left->costJoin (preds, right);

			} else {
				fail (where + ": an op that is neither a scan nor a join");
				return make_shared <MyDB_Stats> ();
			}

			// (4) compare the stats
			MyDB_StatsPtr stored = op->getStats ();
			if (!close (stored->getTupleCount (), recomputed->getTupleCount ()))
				fail (where + ": says it returns " + to_string (stored->getTupleCount ()) + " tuples, but MyDB_Stats says " +
					to_string (recomputed->getTupleCount ()));
			for (auto &a : have) {
				if (!close (stored->getAttVals (a), recomputed->getAttVals (a)))
					fail (where + ": says " + a + " has " + to_string (stored->getAttVals (a)) +
						" distinct values, but MyDB_Stats says " + to_string (recomputed->getAttVals (a)));
			}
			return recomputed;
		}

		void collectAliases (LogicalOpPtr op, set <string> &into) {
			if (op == nullptr) return;
			if (op->isTableScan ()) {
				string a = aliasOfScan (op->toTableScan ());
				if (a != "") into.insert (a);
			} else if (op->isJoin ()) {
				collectAliases (op->toJoin ()->getLeftInput (), into);
				collectAliases (op->toJoin ()->getRightInput (), into);
			}
		}

		bool run (LogicalOpPtr plan, double claimedCost) {

			// what the root must produce
			set <string> aliasSet;
			for (auto &t : tables) aliasSet.insert (t.second);
			vector <ExprTreePtr> top = select;
			for (auto &g : groupBy) top.push_back (g);
			set <string> rootNeeded = attsReferenced (top, aliasSet);

			set <string> found;
			check (plan, rootNeeded, found, "root");

			// (1) every alias scanned exactly once
			for (auto &t : tables) {
				int n = scansPerAlias[t.second];
				if (n == 0) fail ("table " + t.first + " AS " + t.second + " is never scanned");
				if (n > 1) fail ("table " + t.first + " AS " + t.second + " is scanned " + to_string (n) + " times");
			}

			// (2) every predicate applied exactly once, and nothing else
			map <string, int> wanted;
			for (auto &p : queryPreds) wanted[p->toString ()]++;
			for (auto &w : wanted) {
				int n = predUses[w.first];
				if (n < w.second) fail ("predicate " + w.first + " is applied " + to_string (n) + " times; the query has it " + to_string (w.second) + " times");
				if (n > w.second) fail ("predicate " + w.first + " is applied " + to_string (n) + " times; the query has it " + to_string (w.second) + " times");
			}
			for (auto &u : predUses)
				if (wanted.count (u.first) == 0)
					fail ("predicate " + u.first + " is applied but is not in the query");

			// (5) the cost
			if (!close (tupleSum, claimedCost))
				fail ("the ops' tuple counts sum to " + to_string (tupleSum) + ", but the claimed cost is " + to_string (claimedCost));

			return ok;
		}
	};
}

bool SFWQuery :: checkPlan (LogicalOpPtr plan, double claimedCost, map <string, MyDB_TablePtr> &allTables) {
	Checker c (tablesToProcess, getAllPredicates (), valuesToSelect, groupingClauses, allTables);
	return c.run (plan, claimedCost);
}

#endif
