# Arena Combat — Group 07 submission status

## Included
- Existing C game server and Qt client architecture retained.
- Existing server-controlled AI opponents retained.
- New Qt main menu with Single Player vs AI and Human Multiplayer entry points.
- Server controls include game mode and Easy / Normal / Hard AI difficulty.
- New OS Lab overview tab documents the source-backed implementation.
- Existing scheduling/cache experiments, process-group extra feature, xv6 tree and patch files retained.

## Verification performed
- `make -j2`: PASS for all eight non-Qt targets in the preparation environment.
- `make qt`: NOT VERIFIED here because Qt `qmake` is not installed in the preparation environment. Build on Ubuntu/WSL with `qtbase5-dev qt5-qmake`.
- xv6/QEMU boot: NOT VERIFIED in this preparation run.
- Live end-to-end three-module integration: NOT VERIFIED.

## Important official-submission gap
The supplied university instructions require `module1-<Reg-ID>/`, `module2-<Reg-ID>/`, and `module3-<Reg-ID>/`, three integrated tabs, and all M1–M7 requirements from the separate project brief.

The supplied Group 07 source archive/report contains only Member 1 (249621) and Member 2 (249620), with Server and Player modules. No Member 3 registration ID, module source, or detailed M1–M7 project brief was supplied. This archive therefore does NOT invent a third member, does NOT claim all M1–M7 items are satisfied, and is not honestly certifiable as a complete final submission until the missing assignment details and third-member work are provided and integrated.

## Required before final-submission tag
1. Confirm with the instructor whether Group 07 is approved as a two-member exception or provide the third member's exact registration ID and module brief.
2. Map every M1–M7 requirement from the project brief to source files and a repeatable live demo.
3. Build the Qt application on the target Ubuntu/WSL machine and test both modes.
4. Apply the combined xv6 patch to a clean xv6 copy, boot with `make qemu CPUS=1`, run `priotest` and `cputest`.
5. Regenerate experiments if reporting fresh measurements; otherwise label existing CSV/graphs as archived measurements.
6. Each member must make their own incremental Git commits. Do not fabricate Git history or authorship.
7. Update the report with verified test outputs, actual repository URL, final commit hash and confirmed contributions.
