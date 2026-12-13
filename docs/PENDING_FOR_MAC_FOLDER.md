# Not yet copied to yb's Mac folder (the Mac went offline at the end of the 2026-12-13 chat)

Next chat with the Mac connected: append this to vst/PROCESS_LOG.md, download the latest .pkg + zip into projects/house-of-sounds/builds/ as House_of_Sounds_v0.2.1_2026-12-13, mark HANDOFF "Mac CI green", then delete this file.

### L-026 | 2026-12-13 | house-of-sounds | UI | ERROR (Claude)
Mac pluginval timed out (Editor Automation, 15 min) on v0.2.1. The hint-shortening loop dropped 2 characters and added 3 ("..."), so on a narrow line it grew forever. Linux tests passed because fonts measure differently there.
Fix: fitText() (always shrinks) plus a test at widths -10 to 2000. Linux pluginval strictness 10 passes; Mac CI green (12,671 tests, mutation, pluginval VST3+AU, auval, .pkg built).
Rule: any loop that shortens or fits text must provably shrink and must be tested at width 0. Status: closed.
