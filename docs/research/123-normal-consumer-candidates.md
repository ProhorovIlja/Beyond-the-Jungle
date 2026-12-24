# Stage 123
Executed /tmp/a123.py against existing local disc using ISO reader from Stage 121. Level 01 declared executable payload scanned for LW with immediate +8, followed 2–8 instructions later by LHU using the loaded destination register as base. First match per LW. Seven candidate pairs (load, read, read offset):

- 80052370, 8005237c, 0
- 8005239c, 800523a8, 2
- 80052b9c, 80052ba4, 0
- 80052e14, 80052e1c, 0
- 80054c24, 80054c30, 0
- 80054c5c, 80054c68, 2
- 80056e38, 80056e58, 330

Heuristic only: no register-clobber, control-flow or code/data filtering. First six prioritized by compatible offsets; none established as normal consumers. Next inspect surrounding instructions and trace descriptor provenance, index scaling and GTE operations. No fresh checksum, decoder tests or exporter changes. No proprietary assets committed.
