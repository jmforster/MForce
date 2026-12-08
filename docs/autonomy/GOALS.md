# Goals (Matt's space)

Brain-dump big, ambitious, or vague goals here in any form — sentences,
fragments, "wouldn't it be cool if". Decomposing them into prioritized
backlog items (dsp/ or comp/ lanes, or new lanes) is the autonomous
session's job, done at the start of the next run. Items derived from a goal
reference it, so you can trace what happened to each ambition.

## Goals
DSP Lane:
1. Continue to refine ML ears, with the dual goals of matching known
examples to assemble a library of usable instrument patches, and 
measuring "novelty" for unique patches.

2. Physical modeling efforts have produced sounds that are far superior
to previous efforts. The oboe (or really, wind section, have already
made decent oboe, clarinet, bassoon, cor anglais, and piccolo) patch is
sublime, truly. Brass is getting there, but needs more work.. then need to
find the grail of grails.. strings.
Coming out of the recent Articulation work we need to revisit the wind loop
design, and oboe patch specifically, to make it a little less "variable".
Some notes get the characteristic nasal oboe sound but others a much mellower
clarinet- or flute-like sound. Both are great, but should be (at least) 2
patches instead of 1 whose sound varies that widely.
The Junction shaper node is critical to the sound of the loop patches, and tiny
tweaks make big differences in the sound, concentrated in the slope of the middle
section. It's unclear to me whether the periphery of the curve has zero or
just negligible influence, so need to understand that better. We discussed
not-found-in-nature shapes for novel sounds, but don't know if these actually
exists. We should design a sweep or (better) realtime "tweaker" allowing the
user to listen to many shapes in rapid succession, for find-tuning OR novelty-
seeking.

3. Additive synthesis additions have richened the feature set there,
almost to the point where it's daunting to attempt to explore the
possibilities. I've learned the key things to tweak on the oboe patch,
need a user guide for the Additive additions (bandwidth, shimmer, etc.).
We should consider having Bandwidth and Shimmer nodes that get wired in
to Partials like Partials gets wired into Additive (just to keep the
Settings pane manageable). Additive has taken a back seat to physical
modeling of late, but still think there is gold there.. need to pick up
open threads and push into new territory. Also want to explore best-of-
both-worlds patches by grafting physical attacks onto additive sustains.
When we return to autonomy would like to have sub-lanes for Physical *and*
Additive so each round moves ball forward on both fronts.

Composition lane:
1. The goal remains: "plausible" melodies that don't sound computer-
generated. We need to go back to square one (briefly) and work forward
from Figures thru complete Pieces, with 2 adjustments. 1) Don't start
with Mozart, but go back to Mary Had a Little Lamb. 2) Accept that
harmony-first makes things much easier.. build templates with all chords
filled in, then generated Figures / Phrases / Passages to realize the
Piece. This should start with a brainstorm.

UI and Cross-lane:
1. Articulations. Took a couple of passes, but believe we've found the
right design and terminology with PlayNote(PerformedNote) and PerformedNote
having onset and hold.
This is bound to expand, especially in that onsets will need
attributes of their own (how much to dip, how long to slur, etc.). Also need
to finish the Perform/Render boundary with InstrumentClass and rules like
"only default onsets for a non-sustaining instrument".

2. Levering up complexity. The trombone patch is the most complex yet,
thus very hard to understand enough to "hand tweak". Groups and wormholes
have been a good tool to organize complex patches, but it's a labor-
intensive process. Adding some auto-layout and/or auto-grouping logic
to the UI would help. The next level would be a Patch node. Drop it
into the graph, click on Patch setting, brings up file dialog, pick a
pre-existing patch. Its output pin is the output of the whole patch.
This could be used for re-using structures like the loop, and for
creating variants of patches (different final LPF/Reverb, say) without
wholesale copying.

3. Node bypass. Just an idea, and like grouping the devil's in details,
since different node types need different handling. For a one input / one
output node like a filter, it's trivial - just feed raw input to output.
For a leaf Envelope just output Combiner nodes probably N/A... etc.

4. Patch audit. While iterating/sweeping to achieve a sound, patches "grow"
lots of features that may or not be required once the sound is "found." Last
step before library should be an automated audit which disables nodes / sections
of the graph and compares output, to see if any can be eliminated.

5. Composition UI. Soon we should start thinking about a timeline-based UI to
support the full Compose/Perform/Render process.

6. UI usability. Everything "works" but changing settings is fiddly and old-school.
Not sure if ImGUI can support the next generation, where we might want node-face
tweakability via knobs and such. Also not sure ImGUI can be made to look... better,
meaning more professional and less toy-like. Evaluate other options - we're in it
for the long haul.