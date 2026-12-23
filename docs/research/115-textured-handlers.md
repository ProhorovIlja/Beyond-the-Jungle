# Stage 115
Executed existing /tmp/trace114.py ISO reader with instruction dump range changed to 0x80053914..0x80053c9c, against /tmp/disc.bin. Load base 0x80018000. Manual trace with s0 initially record+4. Offsets relative to record start:

|Type|Vertices|Normals|UV source byte offsets in destination order|CLUT source|Page source|
|---|---|---|---|---|---|
|0507|6,4,10|8|15,14,13,12,19,18|16|22|
|0609|6,4,10|8,14,12|19,18,17,16,23,22|20|26|
|0709|6,4,10,8|14|17,16,19,18,21,20|22|24|
|080c|6,4,10,8|14,12,18,16|23,22,21,20,27,26,25,24|28|34|

0709 writes only six UV bytes (53ae8,53af8,53b08,53b1c,53b2c,53b3c), then loads CLUT at 53b40 and page word at 53b60, jumps directly to 53c9c with pointer advance in delay slot. Do not invent fourth UV pair. 0507/0609 jump to shared tail 53c74; 080c falls through. CLUT bit15 cleared by coordinate decode/re-encode. Candidate record sizes 24,28,28,36 respectively, derived from pointer advances. Static trace only; no runtime validation or exporter modification. Disc checksum not rerun this turn. No proprietary assets committed.
