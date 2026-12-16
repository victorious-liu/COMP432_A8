# Reflection

Half a page, written by you with no AI, after everything else is done.
Answer these, in prose or as a short list:

1. Of the design decisions in Section 4 of the handout, which one did the
   tool get wrong, or do something surprising with, before you corrected it?
   What did it do, and how did you notice (a wrong hash, a wrong line in
   physical.txt, a slow query, ...)?
   The tool followed the design decisions pretty well for the most part and made note to ask questions when there were design decisions that were missing in our original specification. Something that surprised me was how it went ahead and tried building its own script that mirrors SConstruct just because it wasn't installed.

2. The reload exercise (handout, Section 3): which attributes did you sort
   on and build B+-trees on, which queries got faster and by how much, and
   which got slower or could not be helped?  A table has one organization,
   so you had to give something up: what, and why that?
   We sorted: 
   - lineitem on l_orderkey
   - orders on o_orderkey
   - part on p_partkey
   - partsupp on ps_partkey
   Some queries ran faster: Q15 went from 1.49s to 0.33s, Q9 went from 7.49s to 1.90s, Q11 went from 3.26s to 1.41s, and Q6 went from 1.70 to 0.80s. Some queries ran slower: Q12 went from 0.77s to 0.96s. It gained two merge joins on the order key, but in the heap plan those joins were scan joins that hashed very small inputs (14 records and 1,581 records). A scan join against a small hash table can be cheaper per record than a merge join's comparisons. So with the current implementation, which picks a merge join whenever both inputs are sorted, isn't always the faster choice. We can only sort on one attribute so we couldn't sort lineitem on l_shipdate, which would have helped Q1, Q5 and Q8. 

3. If you ran out of time somewhere, or a stage is not complete, say so
   here, and say what works.
   We were able to complete everything on time!

4. One thing about executing queries that you understand now and did not
   understand when you started.
   The fact that table scans can be folded into joins by filtering the table while joining it (during the read process), instead of filtering separately and then joining separately.
