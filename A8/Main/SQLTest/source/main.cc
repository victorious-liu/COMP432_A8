
#include "Lexer.h"
#include "Parser.h"
#include "ParserTypes.h"
#include "MyDB_Catalog.h"
#include "MyDB_Table.h"
#include "MyDB_BufferManager.h"
#include "MyDB_TableReaderWriter.h"
#include "MyDB_BPlusTreeReaderWriter.h"
#include "Sorting.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <unistd.h>

// The A8 driver.  Reads SQL statements (terminated by ';') from standard input.  Usage:
//
//     sqlUnitTest catalogFile tableDirectory [--plan-only] [--pages N]
//
// When standard input is a terminal you get a prompt; when it is a file or a pipe you do not,
// so that    sqlUnitTest myCat . < queries.sql    produces clean output.
//
// Statements:
//
//   CREATE TABLE t (...);                        a heap file
//   CREATE TABLE t (...) AS SORTED ON att;       a file kept sorted on att
//   CREATE TABLE t (...) AS BPLUSTREE ON att;    a B+-tree on att
//   LOAD t FROM file;                            load a text file (one record per line, | separated)
//   SELECT ... ;                                 optimize, run, and print the answer
//   EXIT; or QUIT;
//
// After each query runs, the physical plan that was used is written to the file physical.txt
// (in the current directory), and the number of rows in the answer, the XOR of the hashes of
// those rows, and the time taken are printed.
//
//   --plan-only   optimize and print the logical plan, but do not run anything
//   --pages N     the number of 128KB pages in the buffer pool (default 1024, which is 128MB)

using namespace std;

string toLower (string data) {
	transform (data.begin (), data.end (), data.begin (), ::tolower);
	return data;
}

// the number of pages of RAM that a sort may use for its runs.  Sorting is done with
// half of the buffer, so that the reads from the input file have somewhere to live
int runSizeFor (MyDB_BufferManagerPtr myMgr) {
	return (int) (myMgr->getNumPages () / 2);
}

// creates the reader/writer for a table, depending upon the type of the file
void makeReaderWriter (MyDB_TablePtr table, MyDB_BufferManagerPtr myMgr,
	map <string, MyDB_TableReaderWriterPtr> &allTableReaderWriters,
	map <string, MyDB_BPlusTreeReaderWriterPtr> &allBPlusReaderWriters) {

	string name = table->getName ();
	if (table->getFileType () == "bplustree") {
		allBPlusReaderWriters[name] = make_shared <MyDB_BPlusTreeReaderWriter> (table->getSortAtt (), table, myMgr);
		allTableReaderWriters[name] = allBPlusReaderWriters[name];
	} else {
		allTableReaderWriters[name] = make_shared <MyDB_TableReaderWriter> (table, myMgr);
	}
}

int main (int numArgs, char **args) {

	// make sure we have the correct arguments
	if (numArgs < 3) {
		cout << "args: catalog_file directory_for_tables [--plan-only] [--pages N]\n";
		return 0;
	}
	bool planOnly = false;
	size_t numPages = 1024;
	for (int i = 3; i < numArgs; i++) {
		string a = args[i];
		if (a == "--plan-only") planOnly = true;
		else if (a == "--pages" && i + 1 < numArgs) numPages = (size_t) atol (args[++i]);
		else {
			cout << "unknown option " << a << "\n";
			return 1;
		}
	}
	bool interactive = isatty (0);
	string tableDir = args[2];

	// create a buffer manager: 128KB pages, numPages of them.  Temporary (anonymous) pages that
	// do not fit are written to tempFile in the current directory
	MyDB_BufferManagerPtr myMgr = make_shared <MyDB_BufferManager> (131072, numPages, "tempFile");

	// open up the catalog file and get every table in it
	MyDB_CatalogPtr myCatalog = make_shared <MyDB_Catalog> (args [1]);
	map <string, MyDB_TablePtr> allTables = MyDB_Table :: getAllTables (myCatalog);

	// these are the reader/writers for the tables; a B+-tree is in both maps
	map <string, MyDB_TableReaderWriterPtr> allTableReaderWriters;
	map <string, MyDB_BPlusTreeReaderWriterPtr> allBPlusReaderWriters;
	for (auto &a : allTables)
		makeReaderWriter (a.second, myMgr, allTableReaderWriters, allBPlusReaderWriters);

	// this writes everything back into the catalog; called before we exit
	auto saveCatalog = [&] () {
		for (auto &a : allTables)
			a.second->putInCatalog (myCatalog);
		myCatalog->save ();
	};

	// print out the intro notification
	if (interactive) {
		cout << "\n          Welcome to MyDB v0.1\n\n";
		cout << "\"Not the worst database in the world\" (tm) \n\n";
	}

	// and repeatedly accept statements
	while (true) {

		if (interactive)
			cout << "MyDB> ";

		// this will be used to collect the statement
		stringstream ss;
		bool gotOne = false;

		// get a line
		for (string line; getline (cin, line);) {

			// strip SQL comments
			size_t c = line.find ("--");
			if (c != string :: npos)
				line.resize (c);

			// see if it has a ";" at the end
			size_t pos = line.find (';');

			// it does!!  so we are ready to parse
			if (pos != string :: npos) {

				gotOne = true;

				// append the last line
				line.resize (pos);
				ss << line;

				// see if we got a "quit" or "exit"
				string whole = ss.str ();
				vector <string> tokens {istream_iterator <string> {ss}, istream_iterator <string> {}};
				if (tokens.size () == 1 && (toLower (tokens[0]) == "exit" || toLower (tokens[0]) == "quit")) {
					if (interactive)
						cout << "OK, goodbye.\n";
					saveCatalog ();
					return 0;
				}
				if (tokens.size () == 0)
					break;

				// see if we got a "load soandso from afile"
				if (tokens.size () == 4 && toLower (tokens[0]) == "load" && toLower (tokens[2]) == "from") {

					// make sure the table is there
					if (allTableReaderWriters.count (tokens[1]) == 0) {
						cout << "Could not find table " << tokens[1] << ".\n";
						break;
					}
					MyDB_TablePtr table = allTables[tokens[1]];
					MyDB_TableReaderWriterPtr target = allTableReaderWriters[tokens[1]];
					cout << "OK, loading " << tokens[1] << " from text file";
					if (table->getFileType () == "bplustree")
						cout << " into a B+-tree on " << table->getSortAtt ();
					else if (table->getFileType () == "sorted")
						cout << ", sorting on " << table->getSortAtt ();
					cout << ".\n";
					cout.flush ();
					auto start = chrono :: steady_clock :: now ();

					pair <vector <size_t>, size_t> res;
					if (table->getFileType () != "sorted") {

						// a heap file, or a B+-tree (whose append () builds the tree)
						res = target->loadFromTextFile (tokens[3]);

					} else {

						// a sorted file (Stage 2).  The text file is loaded, in file order, into a
						// scratch heap table in the table directory; the scratch table is then
						// sorted (TPMMS) into the real table, and killed.  Sorting only reorders the
						// records, so the counts from the scratch load are exact for the real table
						MyDB_TablePtr scratch = make_shared <MyDB_Table> (tokens[1] + "_scratch",
							tableDir + "/" + tokens[1] + "_scratch.bin", table->getSchema ());
						{
							MyDB_TableReaderWriter scratchRW (scratch, myMgr);
							res = scratchRW.loadFromTextFile (tokens[3]);

							// empty out the real table (as loadFromTextFile does), so that a reload
							// does not append to what is already there
							table->setLastPage (0);
							(*target)[0].clear ();
							makeReaderWriter (table, myMgr, allTableReaderWriters, allBPlusReaderWriters);
							target = allTableReaderWriters[tokens[1]];

							MyDB_RecordPtr lhs = scratchRW.getEmptyRecord ();
							MyDB_RecordPtr rhs = scratchRW.getEmptyRecord ();
							function <bool ()> comp = buildRecordComparator (lhs, rhs, "[" + table->getSortAtt () + "]");
							sort (runSizeFor (myMgr), scratchRW, *target, comp, lhs, rhs);
						}
						myMgr->killTable (scratch);
						cout << "Sorted on " << table->getSortAtt () << ".\n";
					}

					// and record the various counts
					table->setDistinctValues (res.first);
					table->setTupleCount (res.second);
					auto stop = chrono :: steady_clock :: now ();
					cout << "Load time: " << chrono :: duration <double> (stop - start).count () << " seconds\n";
					saveCatalog ();
					break;
				}

				// get the string to parse
				string parseMe = whole;

				// add an extra zero at the end; needed by lexer
				parseMe.push_back ('\0');

				// now parse it
				yyscan_t scanner;
				LexerExtra extra { "" };
				yylex_init_extra (&extra, &scanner);
				const YY_BUFFER_STATE buffer { yy_scan_string (parseMe.data(), scanner) };
				SQLStatement *final = nullptr;
				const int parseFailed { yyparse (scanner, &final) };
				yy_delete_buffer (buffer, scanner);
				yylex_destroy (scanner);

				// if we did not parse correctly
				if (parseFailed) {

					// print out the parse error
					cout << "Parse error: " << extra.errorMessage << "\n";

					// get outta here
					if (final != nullptr)
						delete final;
					break;

				// if we did parse correctly
				} else {

					// see if we got a create table
					if (final->isCreateTable ()) {

						string tableName = final->addToCatalog (tableDir, myCatalog);
						if (tableName != "nothing") {
							MyDB_TablePtr temp = make_shared <MyDB_Table> ();
							temp->fromCatalog (tableName, myCatalog);
							allTables[tableName] = temp;
							makeReaderWriter (temp, myMgr, allTableReaderWriters, allBPlusReaderWriters);
  							cout << "Added table " << tableName << "\n";
							saveCatalog ();
						}

					} else if (final->isSFWQuery ()) {

						// check it
						string err = final->check (allTables);
						if (err != "") {
							cout << "Semantic error: " << err << "\n";
						} else {

							// optimize it
							auto start = chrono :: steady_clock :: now ();
							pair <LogicalOpPtr, double> myPlan = final->optimizeQuery (allTables);
							if (myPlan.first == nullptr) {
								cout << "(no plan was produced)\n";
							} else if (planOnly) {
								cout << "Cost: " << myPlan.second << "\n";
								myPlan.first->print ();
							} else {

								// run it, writing the physical plan to physical.txt
								ofstream physical ("physical.txt");
								physical << "Query: " << whole << "\n\n";
								ExecContext ctx (allTableReaderWriters, allBPlusReaderWriters, myMgr, tableDir, physical);
								SFWQuery :: Result res = final->getQuery ().execute (ctx, myPlan.first);
								auto stop = chrono :: steady_clock :: now ();
								double secs = chrono :: duration <double> (stop - start).count ();
								physical << "\nrows: " << res.numRows << ", hash: 0x" << hex << res.hash << dec
									<< ", time: " << secs << " seconds\n";
								physical.close ();
								cout << "rows: " << res.numRows << ", hash: 0x" << hex << res.hash << dec << "\n";
								cout << "Query time: " << secs << " seconds\n";
							}
						}
					}

					// get outta here
					if (final != nullptr)
						delete final;
					break;
				}

			} else {
				ss << line << "\n";
				if (interactive)
					cout << "    > ";
			}
		}

		// end of input
		if (!gotOne) {
			if (interactive)
				cout << "\n";
			saveCatalog ();
			return 0;
		}
		if (!interactive)
			cout << "\n";
	}
}
