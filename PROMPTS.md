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

<your interactions with the AI for Stage 1 go here, as they happen>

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

<your interactions with the AI for Stage 2 go here, as they happen>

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

<your interactions with the AI for Stage 3 go here, as they happen>

----------------------------------------------------------------------
