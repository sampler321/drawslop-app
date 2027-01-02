# Live oil

`src/oil.blood` (colours along the stroke), material 17 in `native/shaders.hlsl.h` (what one pixel shows).

A stroke is a path with 24 bristle tracks. While it is painted, each track reads the wet paint of its layer (`Bed`, a grid of
colours) just ahead of the brush, takes some along, and lays what it carries. The colours each track laid are kept with the
stroke in `Shape.oil`, so undo, move, bend, copy, cut and save need no replay. A stroke that met no other paint keeps nothing.
Furrows, the bead at the edges, dry gaps, ragged ends and light are worked out from the path at the size asked for.

## Measured in Fresco (films)
Fractions are along the line between two colours in the pigment space of `to_pig()`.

- **Same pigment law as the watercolour.** Along blue to gold gradients of the round oil it fits within 1 to 2 of 255 (a plain average is off by up to 6).
  What differs is how much mixes and where: oil does not run after the stroke, it is dragged by the brush.
- **Round, untouched settings:** nothing is carried on. In the crossing the paint below shows through by about 0.18 at pressure 0.3 and 0.03 at 0.65.
- **Chunky, mixing 100:** crossing a line 0.7 brush widths wide, the brush takes up 0.16 to 0.27 of its colour; right behind it lays 0.20, which rises to
  0.33 over the next three widths, and it never comes back to its own colour. The outermost bristles take up far more than the rest, others hardly any: streaks.
- A stroke that starts on wet paint goes from the old colour to its own over about one brush radius.
- Light pressure covers fully down to about 0.1; below that paint sits only on the threads of the canvas.
- Ridges in Fresco's round brush change brightness by about 2%. Ours are stronger on purpose; Thickness sets them.

The chunky preset ships at Mixing 65, so its own colour returns after about six widths and painting over wet ground does not use it up; 100 is what was filmed.

`mixing()` turns the Mixing slider into these lengths. Between the two ends measured, its course is a guess.

## Heads
A brush may have a head (`Brush.head`, `src/head.blood`): a kind and a few measures. Oil brushes from before have none, and nothing about them changed.
- Three sums say what a head is like: `bundle()` how near the middle of a bundle of hairs a spot is, `parted()` below which value it stays dry, and `past()` how far
  the paint reaches beyond the line. They stand twice, in Blood for what is picked up and laid down, in the shader (`bundle`, `parted`, `headed`) for what one sees.
  `src/head_tests.blood` has a table of values taken from the shader's text: change both, or that test fails.
- The head travels in the last row of a stroke (`head_row()`), in places the grain leaves free: `follow` kind, `scale` bundles, `rough` split, `angle` slant, `seed` reach,
  `amount` how much canvas stays bare. Kind 0 takes the old branch everywhere.
- Gaps finer than a pixel turn into an even, thinner tone, so a fan does not flicker when one zooms out.
- Two colours are kept in `Shape.oil` like paint the brush met. `dye_oil()` changes them afterwards.
