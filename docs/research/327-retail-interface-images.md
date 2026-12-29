# Stage 327 — Retail interface images

Local disc inventory st290/inventory.json and disc.bin: 492 TIM paths, headers 172 flags=2, 163 flags=9, 157 flags=8, all magic=16. All 172 direct-color blocks satisfy length=12+2*w*h and exact EOF. Extracted Level 01 DATA2/DATA3 direct-color images and root LEGAL/LOADING locally, RGB555 expanded by floor(channel*255/31), no transparency emulation. Reference https://psx-spx.consoledev.net/cdromfileformats/ .

Visually inspected CONTROL.TIM (320x240, SHA256 prefix 0ba2f3a8fd0d): explicitly demo artwork, labels D-pad RUN/VINE DIRECTION, Select EXIT DEMO, Start PAUSE/OPTIONS, Square USE POWERUP, Triangle JUMP, Circle ATTACK, Cross CROUCH, Cross Start prompt. This conflicts with earlier external retail control lists; do not treat demo artwork as retail default mapping. INSTRUCT.TIM (320x240, prefix 096b5bdbfcbb) visually shows loading illustration and rift-to-ShenRak instruction, not a settings menu.

Other validated dimensions: TITLE, SCORE, SCR_L1, ACTIVIS, LEGAL, LOADING all 320x240; SAVEBACK, SAVEMAP, SAVEMAP2 160x256; BACKGROU 256x32. Shell executable path PITFALL/SHELL/SHELL.EXE size 284672. Indexed images not decoded in this stage. No runtime tests, no proprietary assets committed. Previous Stage 322/323 controller order conflict remains to be independently resolved from instructions.
