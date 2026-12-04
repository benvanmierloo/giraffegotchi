#pragma once
struct DrawCtx;

// The drink glass (the universal drink, never per-species): a 20x26 pixel-art
// tumbler centred on (cx, cy), water at fillPct (0..100). Call from a
// custom-draw callback; the draw:: helpers cull against the clip area.
void drawDrink(DrawCtx& dc, int cx, int cy, int fillPct);
