---
id: 338
title: Systematic 3D conversion for 90 percent of objects
milestone: M1
status: doing
owner: gpt
suggested: gpt
priority: high
tier: 0
claude-only: no
user-check: yes
depends-on: []
reviewed: no
---

## Goal

Second owner priority after movement performance (272): use shared conversion rules to make at least 90% of objects look correct in 3D.

## Context

The owner is supplying screenshots and expected behavior. Initial examples include aligned upper facades (335), fixed sign planes and visible joins (336), and damaged pitched roofs (337). Owner captures of the charging robot on ENCDET/e0 also show an occlusion defect and a reported color mismatch to check against Classic. The examples identify symptoms; they do not establish a single cause. The exterior void is tracked separately in 145.

## Acceptance

- After intake, agree what counts as an object and define the coverage denominator before reporting a percentage. Record how variants, repeated instances and unclassified objects are counted.
- Count placed instances across maps, rank families by frequency and start with the most common. Use shared conversion rules first. When geometry cannot be inferred reliably, define one explicit shape or placement override for the recurring asset and reuse it at every instance.
- Owner examples: give tables real tops and sides, keep tabletop clutter attached, fix fences and doors to their own planes, and seat portholes, corner trim and exposed rebar on the supporting wall. Keep multipart sprites joined until modeled; use the shuttle and Poseidon facade as examples. Compare Poseidon in Classic as its 2D presentation was also reported incorrect. Vary inferred back walls using compatible sections of the same original exterior without repeating unique signage.
- For every building, use the visible exterior of that same building to reconstruct unseen outer walls. Continue mixed panel runs with their own mix and order. Keep uniform walls uniform. Respect corners, material changes and storeys. Preserve actual openings. Do not duplicate signs, doors, windows, posters or interior decoration. Check both mixed and uniform examples across families beyond the Gecko sheet set. List ambiguous or unsupported cases separately.
- Keep the original sprite appearance with simple geometry. For chairs and tables with open legs, map the drawn legs and rails to the sides of a box, put a slightly wider plane on top and use a two-sided back where applicable. Fit cabinets and shelves to rectangles. Compare against the original silhouette, palette and contrast. Keep successful benches. Restore original-style shadows on the floor under the fitted seats without darkening the floor twice.
- Group repeatable failures by asset family. Compare original assets and matched Classic/3D views, then validate each shared conversion rule on other examples, including a map not used to derive it.
- Report verified coverage, open exceptions and performance impact. Preserve the original view and the movement performance priority.

## Out of scope

One-off placement patches as a substitute for shared conversion rules.

## Log

2026-12-05: Owner assigned priority two. Evidence intake is open. No implementation started.

### 2026-12-15 gpt, recurring buildings first

Done: Scanned 270 cached elevations of 176 installed maps, matching each scene checksum and map resource to its provenance. A candidate is a placed art variant (object type and FRM) used at least twice. Count source objects by map, elevation and serial once, roof tiles separately, and rendered parts separately from placements. Exclude signs, landmarks and other assets reserved for redrawing. A placement count alone does not show that a model looks correct. No overall quality percentage claimed.

First pass: shared adobe roof caps. See [paired views and limits](../runs/338-building-caps/README.md). The RPU scan selects 2,615 of 2,847 ADB roof tiles in 49 connected roofs across 12 elevations. Mixed roofs and a narrow fragment stay on the existing path.

Next: seat recurring corner trim and portholes on their supporting walls, starting with VCTYDWTN/e0 tile 15125 and the Tap House. Continue through other roof and upper facade families, doors, fences, furniture, fixtures and props. Check the side profile of tbl1000.frm, whose top has zero thickness at 196 placements. Keep unique art and signs separate.

Check: paired Classic, game and fly captures in the evidence above. Run the exporter tests, CTest, roof_edge_check.py, the paired tour and the full game regression.

### 2026-12-16 gpt, recurring Vault City attachments

[Matched views and checks](../runs/338-facade-attachments/README.md) cover 90 VCWIND placements and 63 VCCORN placements across VCTYDWTN, VCTYCOCL and VCTYCTYD. The turned view follows actual wall runs after the corner cuts. Two joined faces carry the trim. The regular camera keeps the original panels.

The first review found floating material even where orientations were correct. The new contact check detected seven failures on the earlier export. The revised export passed all 153 placements. CTest passed 39/39 and exporter tests passed 191/191. All 18 NCR1 control pairs were pixel-identical. The existing map boundary still clips the information center in a rear view. Inferred wall materials still need work.

Next: upper facade continuity (335), damaged pitched roofs (337), mixed roofs, upper wall trim, wall material and opening checks, then repeating furniture and other props. Leave the owner's visual check open.

### 2026-12-16 gpt, roof profiles

Done: [Upright upper facades](../runs/335-upper-facades/README.md) cover the three New Reno examples under 335. [Roof profiles](../runs/337-roof-profiles/README.md) cover the pitched roofs under 337, the General Store parapet on BROKEN1 and matching forms on NAVARRO and RAIDERS1, mixed adobe edges on NCR3 and VCTYCOCL and the narrow cap on NCR1.
Check: The profile pass changed eight of the 21 checked elevations. Reviewed 50 targeted pairs and 36 tour pairs. The regular regression has 154 exact pairs against #640. This compares consecutive builds and leaves the repository references untouched.
Next: Exposed steel, material on inferred wall backs, openings and fences. The mixed storeys at ABBEY and the rear boundary at the information center remain open. Keep the owner's visual check separate.

### 2026-12-16 gpt, exposed roof steel and sheet walls

Done: [Geometry checks and matched views](../runs/338-wall-runs/README.md) show supported roof-edge steel and exterior material on inferred sheet-metal backs. The exporter selected 1,183 of 1,611 JA/JB linings in 35 elevations. This counts eligible sections only.
Check: All eight normal and Classic pairs matched across four maps. Checked 44 targeted pairs and 57 KLADWTWN fly pairs. RNDCAFE and DENBUS1 have no remaining flat rebar by the shape check. An unsupported TP076 square at 7259 in KLADWTWN keeps its original art.
Next: Check repeated doors and gates against their jambs, connect fence rows, then continue through wall openings, remaining roofs, furniture and fixtures.

### 2026-12-16 gpt, doors and runway railings

Done: [Matched doors, shutters and railings](../runs/338-doors/README.md) cover the flight projection, the shared closed WAREH13 threshold fit and 161 standing SFROAD11 sections on four rows. Keep the 11 existing flat sections on the ground.
Check: Release, CTest 39/39, exporter 201/201. The ordinary and Classic controls matched. Fully open doors matched in all ten flight views. Checked 78 Klamath flight pairs and the new reader with an earlier baked sidecar.
Next: Confirm which full-height wall art the source maps flagged as flat, and compare the vault glass against Classic. Continue with remaining building and furniture families.

### 2026-12-16 gpt, missing wall sections and glass

Done: [Original game, regular and flight views](../runs/338-openings/README.md) cover recovered straight wall sections, matching grilles and fans and the glass blend on thin panes. Recovered 16 wall sections in ENCFITE, 17 in SFELRONB and seven in ENCDET.
Check: ENCFITE matched the original regular view. The three regular glass views now show the rooms beyond. The report covers the five outlying source pixels in ENCDET. CTest passed 39/39 and the exporter passed 203 tests.
Next: Continue the survey of repeating roof profiles, then furniture and mounted fixtures. Isolated panels without supporting geometry stay on the original path.

### 2026-12-16 gpt, roof survey and shared profiles

Done: [Roof census, paired views and remaining exceptions](../runs/338-roof-survey/README.md). The new rules reached 207 of 698 components on 69 maps. Restored 2,501 flat squares and built 83 tent assemblies and 16 warehouse or brick rims. These are counts of affected components. They do not measure visual acceptance.
Check: All 26 regular and Classic comparisons matched. The first pass showed warehouse window sheets over the rim. Checked the revised bevel at 19 attachments and on low and high views of SFDOCK and KLAMALL. The standard tour covered 36 pairs.
Next: Repeating furniture and props under 338 and 191. Retain mixed unsupported roofs and partial components as exceptions. Leave unique art, signs and the owner check separate.

### 2026-12-16 gpt, recurring seating

Done: [Seating geometry, matched views and placements](../runs/338-seating/README.md). The profiles cover 63 recurring variants with 2,854 placements across 97 maps. The loader resolves flight-only replacements for inferred flat seating.
Check: Geometry inspected at 405 placements. Ten regular and Classic pairs matched. The 62 flight and 36 tour comparisons include control views. CTest 39/39 and exporter 213/213. The walk control failed on both builds. Timing was noisy on both.
Next: Continue recurring furniture and props. The estimates for unseen sides and the owner's visual review stay separate.

### 2026-12-16 owner direction, repeated geometry

Open: Follow the original sprite on simple chair and table planes. The first seating pass was too detailed. Check floor shadows against Classic in a separate pass.
Open: Apply the same-building exterior rule to all house families. PR #642 handled compatible sheet walls on 35 elevations. Check the remaining families and ambiguous building boundaries, including solid and mixed facades.

### 2026-12-16 gpt, floor contact under seats

Done: [Contact patches under open and solid seats](../runs/338-seat-shadows/README.md). The floor follows fitted supports in flight and uses the stronger of the two shadows where they overlap.
Check: Verified 467 objects in 18 scenes. Regular and Classic matched on 24 pairs. Reviewed 66 flight and 36 tour pairs. CTest 40/40, exporter 218/218. Timing was noisy.
Next: Apply the same-building rule to mixed and uniform exterior walls. Continue using original art on simple furniture shapes.

### 2026-12-16 gpt, exterior wall runs

Done: [Exterior examples, selection rules and exceptions](../runs/338-house-backs/README.md). Matched 6,890 rear rows on 62 maps to their street panels. Kept uniform runs uniform and used the visible mix on varied runs. Restricted selection on shared roofs after checking two neighboring buildings in NEWR4. Window walls without usable panels still stop the search. Checked 11 views against the first correction in Klamath and Vault City.
Check: All 14 regular and Classic comparisons, 6,239 masks and nine street crops matched. Checked 37 sections on the two corrected walls. CTest 40/40 and exporter 222/222.
Next: 494 lining rows lack a reliable source. Keep these and unsupported wall cuts separate from verified coverage. Continue with simple sprite-based tables and other furniture following the revised seating example.

### 2026-12-16 gpt, tables and work surfaces

Done: [Profiles, placement counts and matched views](../runs/338-tables/README.md). The survey found 1,002 tables across 82 maps from 1,209 source records. Joined complete parts, kept openings and corrected the metal support contrast after review.
Check: Earlier comparisons covered 91 paired views and a 57-frame tour. Six metal comparisons, three normal views, the 1.24.1 cache upgrade and reuse check, CTest 40/40 and full exporter tests 227/227 cover the revised build.
Next: Three unmatched pieces and the other families listed in the report remain separate. Continue with rectangular storage furniture when work resumes. Owner flight review stays open.
