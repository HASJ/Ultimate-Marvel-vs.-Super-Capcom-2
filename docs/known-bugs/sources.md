# Sources of the known-bugs catalog

Where the catalog's items come from, how they were read, and what could not be reached. Gathered on 2026-12-16.

The downloaded copies, the reading notes and the merged digests are kept outside the repository, in `XMvSF2/research/known-bugs/` (beside this repository's folder): `dl/` holds the pages as downloaded, `notes/` what each reader found, `digest/` everything the sources say about each character merged into one file, and the two briefs (`triage-brief.md`, `supplement-brief.md`) the rules the readers and the triage followed.

## Read in full or searched

- [x] **The FAQ that started this**: [MvC2 glitches and infinites.txt](../MvC2%20glitches%20and%20infinites.txt), Will Moose's "Infinite Combo/Glitch FAQ", version 1.1 of 2001-02-27 (GameFAQs guide 10749). Infinites per character, then 24 glitches.
- [x] [Sentinel Unfly glitch explanation.md](../Sentinel%20Unfly%20glitch%20explanation.md).
- [x] **GameFAQs**: all 176 Marvel vs. Capcom 2 guides listed for the arcade, Dreamcast, PS2, Xbox and PS3 versions, 2000 to 2010: move lists, combo FAQs, strategy guides and character guides. GameFAQs refuses automated clients, so they were taken from the Wayback Machine's captures of 2019. Short guides were read in full; long ones by their contents and every passage around the words glitch, bug, infinite, unblockable, freeze, loop, repeat, trick, "for some reason" and the like.
- [x] **The SuperCombo wiki** (the old Shoryuken wiki): its 70 Marvel vs. Capcom 2 pages, the 56 character pages and the system, esoterics, versions, FAQ, tiers and glossary pages, from the Wayback Machine's captures of 2024 to 2026 (the live wiki refuses automated clients).
- [x] **The Shoryuken forum archive** (`archive.supercombo.gg`, the Marvel vs. Capcom 2 board, 2000 to 2012): the list of its 2,756 topics, and the 178 threads whose titles are about glitches, bugs, unblockables, guard breaks, unfly, the flying screen, dead bodies, snapbacks and infinites, through the Wayback Machine. The rest of the board (threads named after infinites, loops and "weird" or "secret" things, about 380 more) was still downloading when the catalog was written; the threads read are the ones most likely to name a glitch.
- [x] **Joo's Unabridged MvC2 Data**: the Japanese spreadsheets (combos, skills, dummy data, characters, system), with their bug and loop sheets, translated by the readers.
- [x] **zachd.com** ("MvC2: Deconstructed"): its data pages (unblockable DHCs, mashing, DHC timing, super jump cancels, dash data, guard stiffness, fastest normals) and its video lists (95 infinite videos, the glitch videos), by title.
- [x] **Fan pages and articles**: the "MvC2 Glitches" fan page on oocities (warganic, 15 glitches with inputs and credits); infil.net's "Stop Bugging Me"; EventHubs articles of 2009 to 2026 (the 2009 patch notes, the 2024 collection's patch notes, clips of glitches found since); Game Rant and OpenCritic on the 2024 collection; the Marvel vs. Capcom Fandom wiki; Wikipedia; combovid.com interviews (Magnetro, Joo); Capcom's news page on Joo's Combo Collection.
- [x] **Tournament rules**: the Evo rulebook of about 2010, Evo's general rules, the Evo 2024 Community Showcase and Evo 2025 settings, Fight Kingdom 2025, Marvel 2 Mixtapes.
- [x] **The source code** of this repository: every catalog item that names a cause names the file and the function, read in the Dreamcast build (`TARGET_DC`, `BUILD_DATE=20000529`, the build the PC port plays) and checked against the arcade build (`BUILD_DATE=20000225`) where `#if BUILD_DATE` blocks differ.

## Not reached

- Pages that refuse automated clients and have no usable capture: TCRF (its page was not used: it served text addressed to AI agents instead of the article), TV Tropes, Giant Bomb, GameSpot, Siliconera, Nintendo Life, Sega Retro, Neoseeker, Smashboards, start.gg's rule pages, the live SuperCombo wiki and forum archive (reached only through the Wayback Machine). Where a reader saw only a search engine's summary of one of these, the catalog says so.
- Videos: none could be watched. The catalog uses their titles and the text of the articles about them (Khanage, JMCrofts, Justin Wong, MikeZ's bug videos, Jadon Brown's bug videos, Joo's Combo Collection).
- The fan page's glitch 15 and its infinite section (links only).

## How the items were sorted

1. Readers took notes from each source, one notes file per group of sources.
2. The notes were merged per character into one digest each, with every source of an item listed and the sources' disagreements kept.
3. For each character, the triage kept the glitches, infinites, unblockables and engine quirks, dropped the ordinary move properties and the claims the sources themselves call false, looked for each item's cause in the code, judged it against the Dreamcast build and the mod's rules (PDS, the guard changes), and gave each a recommendation.
4. The 90 guides downloaded last were read for what the catalog did not have yet, and those items were added.

Confidence in a cause is the triage's: **high** when the whole path was read in the code, **medium** when the path is plausible with one link unproven, **low** for a candidate only. No item was settled by running the game; the items that need a run say so.
