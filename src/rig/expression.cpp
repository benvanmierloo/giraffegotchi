#include "expression.h"

namespace {

bool has(RoleMask m, int r) { return r >= 0 && (m & roleBit(r)); }

// A drawn-in eye pair, or the pupils if the set lacks either side.
void eyes(Expression& x, RoleMask m, int l, int r) {
  if (has(m, l) && has(m, r)) { x.eyeL = (int8_t)l; x.eyeR = (int8_t)r; }
  else { x.eyeL = x.eyeR = -1; }
}

void mouth(Expression& x, RoleMask m, int role) { x.mouth = (int8_t)(has(m, role) ? role : R_MOUTH_SMILE); }

void extras(Expression& x, RoleMask m, int a, int b = -1, int c = -1) {
  const int in[EXPR_MAX_EXTRAS] = {a, b, c};
  int n = 0;
  for (int i = 0; i < EXPR_MAX_EXTRAS; i++)
    if (has(m, in[i])) x.extras[n++] = (int8_t)in[i];
}

}  // namespace

// The design D6 table. Exhaustive switch, no default: env:native builds with
// -Werror=switch, so a new Emotion fails `bun native` until it gets a row here.
Expression expressionFor(Emotion e, RoleMask m) {
  Expression x;
  switch (e) {
    case Emotion::Happy:
      break;   // pupils (follow), smile; idle may swap in the grin (group 5)
    case Emotion::Excited:
      eyes(x, m, R_EYES_STAR_L, R_EYES_STAR_R);
      mouth(x, m, R_MOUTH_OPEN);
      x.hop = true;
      break;
    case Emotion::Hungry:
      eyes(x, m, R_EYES_HUNGRY_L, R_EYES_HUNGRY_R);
      mouth(x, m, R_MOUTH_O);
      x.breathPct = 75;
      break;
    case Emotion::Thirsty:
      eyes(x, m, R_EYES_TIRED_L, R_EYES_TIRED_R);
      mouth(x, m, R_MOUTH_TONGUE);
      extras(x, m, R_SWEAT);
      x.breathPct = 75;
      break;
    case Emotion::Bored:
      eyes(x, m, R_EYES_BORED_L, R_EYES_BORED_R);
      mouth(x, m, R_MOUTH_FLAT);
      x.breathPct = 65;
      x.headDrop = 1;
      break;
    case Emotion::Sad:
      eyes(x, m, R_EYES_SAD_L, R_EYES_SAD_R);
      mouth(x, m, R_MOUTH_FROWN);
      x.headDrop = 2;
      break;
    case Emotion::Sick:
      mouth(x, m, R_MOUTH_WAVY);
      extras(x, m, R_SICK_FACE);
      x.breathPct = 65;
      x.slowLook = true;
      x.tint = true;   // a set with sickRecolor tints its skin (giraffe); others use sick_face
      break;
    case Emotion::Dirty:
      extras(x, m, R_DIRT_BODY, R_DIRT_FACE, R_FLY);
      x.flyBuzz = true;
      break;
    case Emotion::Sleepy:
      // Closed eyes (under the mask when the animal has sleep gear).
      x.eyeL = R_CLOSED_L;
      x.eyeR = R_CLOSED_R;
      extras(x, m, R_SLEEP_GEAR);
      x.breathPct = 40;
      x.follow = x.blink = x.mouthOnTouch = false;
      break;
    case Emotion::Reading:
      eyes(x, m, R_EYES_READ_L, R_EYES_READ_R);
      extras(x, m, R_BOOK);
      x.follow = false;
      break;
    case Emotion::Grumpy:
      // Bored's flat lids + Sad's frown: distinct from both, no new art.
      eyes(x, m, R_EYES_BORED_L, R_EYES_BORED_R);
      mouth(x, m, R_MOUTH_FROWN);
      x.headDrop = 1;
      x.blinkPct = 160;
      break;
  }
  return x;
}
