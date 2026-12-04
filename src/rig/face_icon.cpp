#include "face_icon.h"

namespace {

// Back to front, like the rig's slots (S_EAR_L .. S_MOUTH).
const int FACE_ROLES[] = {R_EAR_L, R_EAR_R, R_CREST, R_HEAD, R_PUPIL_L, R_PUPIL_R, R_MOUTH_SMILE};
const int FACE_N = sizeof(FACE_ROLES) / sizeof(FACE_ROLES[0]);

// Is this part drawn in the still face? Appendages only when they show at rest
// (a tic-only crest stays hidden, as on the rig).
bool inFace(const PartSet* set, int role) {
  const PartDef& p = set->parts[role];
  if (!p.img) return false;
  if (role == R_EAR_L || role == R_EAR_R || role == R_CREST) return p.atRest != 0;
  return true;
}

}  // namespace

lv_obj_t* buildFaceIcon(lv_obj_t* parent, const PartSet* set, int32_t box) {
  if (!set || !set->parts[R_HEAD].img || box <= 0) return nullptr;

  // Union of the face parts, in rig space.
  int32_t x0 = INT32_MAX, y0 = INT32_MAX, x1 = INT32_MIN, y1 = INT32_MIN;
  for (int i = 0; i < FACE_N; i++) {
    if (!inFace(set, FACE_ROLES[i])) continue;
    const PartDef& p = set->parts[FACE_ROLES[i]];
    if (p.x < x0) x0 = p.x;
    if (p.y < y0) y0 = p.y;
    if (p.x + p.w > x1) x1 = p.x + p.w;
    if (p.y + p.h > y1) y1 = p.y + p.h;
  }
  const int32_t uw = x1 - x0, uh = y1 - y0;
  const int32_t big = uw > uh ? uw : uh;
  int32_t scale = big > box ? (int32_t)(256 * box / big) : 256;   // fit; never up
  if (scale < 1) scale = 1;
  const int32_t ox = (box - uw * scale / 256) / 2, oy = (box - uh * scale / 256) / 2;

  lv_obj_t* c = lv_obj_create(parent);
  lv_obj_remove_style_all(c);
  lv_obj_set_size(c, box, box);
  lv_obj_set_clickable(c, false);
  lv_obj_set_scrollable(c, false);
  for (int i = 0; i < FACE_N; i++) {
    if (!inFace(set, FACE_ROLES[i])) continue;
    const PartDef& p = set->parts[FACE_ROLES[i]];
    lv_obj_t* o = lv_image_create(c);
    lv_obj_set_clickable(o, false);
    lv_image_set_src(o, p.img);
    lv_image_set_pivot(o, 0, 0);   // scale from the top-left, like the rig
    lv_image_set_antialias(o, true);
    if (scale != 256) lv_image_set_scale(o, (uint32_t)scale);
    lv_obj_set_pos(o, ox + (p.x - x0) * scale / 256, oy + (p.y - y0) * scale / 256);
  }
  return c;
}
