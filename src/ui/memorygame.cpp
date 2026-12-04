#include "memorygame.h"
#include "theme.h"
#include "icons.h"
#include "../core/play.h"
#include "../core/text.h"
#include "../play/tuning.h"
#include "../rig/face_icon.h"
#include "../render/draw.h"

namespace memory_game {
namespace {

using namespace play_tune;

constexpr int N = MEM_COLS * MEM_ROWS;        // 12 cards
constexpr int GAP = 4;
constexpr int GRID_X = (320 - (MEM_COLS * MEM_CARD_W + (MEM_COLS - 1) * GAP)) / 2;
constexpr int GRID_Y = 48;                    // under the 44 px header (the close control sits top right)
constexpr int FACE_BOX = 46;
constexpr uint32_t ADMIRE_MS = 900;           // the last pair stays up a moment before the board closes

enum : uint8_t { DOWN, UP, MATCHED };

lv_obj_t*  s_panel = nullptr;
lv_obj_t*  s_card[N];
lv_obj_t*  s_face[N];                         // built when the card first turns up
lv_obj_t*  s_back[N];                         // the star on the face-down back
lv_obj_t*  s_spark[N];                        // the sparkle on a matched card
uint8_t    s_kind[N];                         // index into s_sets
uint8_t    s_state[N];
const PartSet* s_sets[MEM_PAIRS];
int        s_nSets = 0;
int        s_first = -1, s_second = -1;       // the face-up cards of the current try
uint32_t   s_turnBackAt = 0;                  // 0 = none pending
uint32_t   s_doneAt = 0;
int        s_pairs = 0;
bool       s_active = false;
uint32_t   s_now = 0;

void paint(int i) {
  lv_obj_t* c = s_card[i];
  const uint8_t st = s_state[i];
  if (st == DOWN) {
    lv_obj_set_style_bg_color(c, theme::col(theme::PINK_DEEP), 0);
    lv_obj_set_style_border_color(c, theme::col(theme::PINK_SHADOW), 0);
  } else if (st == UP) {
    lv_obj_set_style_bg_color(c, theme::col(theme::WHITE), 0);
    lv_obj_set_style_border_color(c, theme::col(theme::PINK), 0);
  } else {
    lv_obj_set_style_bg_color(c, theme::col(theme::MINT), 0);
    lv_obj_set_style_border_color(c, theme::col(theme::MINT_DEEP), 0);
  }
  if (s_back[i]) draw::show(s_back[i], st == DOWN);
  if (s_face[i]) draw::show(s_face[i], st != DOWN);
  if (s_spark[i]) draw::show(s_spark[i], st == MATCHED);
}

void turnUp(int i) {
  if (!s_face[i]) {
    s_face[i] = buildFaceIcon(s_card[i], s_sets[s_kind[i]], FACE_BOX);
    if (s_face[i]) lv_obj_align(s_face[i], LV_ALIGN_CENTER, 0, 0);
  }
  s_state[i] = UP;
  paint(i);
}

void onCard(lv_event_t* e) {
  if (!s_active) return;
  const int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (s_turnBackAt || s_state[i] != DOWN || s_doneAt) return;   // a mismatch is showing: taps are ignored
  turnUp(i);
  if (s_first < 0) { s_first = i; return; }
  s_second = i;
  if (s_kind[s_first] == s_kind[s_second]) {
    s_state[s_first] = s_state[s_second] = MATCHED;
    if (!s_spark[s_first]) {                                    // the sparkle: a star in each card's corner
      for (int q = 0; q < 2; q++) {
        const int k = q ? s_second : s_first;
        s_spark[k] = lv_image_create(s_card[k]);
        lv_obj_remove_flag(s_spark[k], LV_OBJ_FLAG_CLICKABLE);
        lv_image_set_src(s_spark[k], &icon_p_star);
        lv_obj_align(s_spark[k], LV_ALIGN_TOP_RIGHT, -3, 3);
      }
    }
    paint(s_first); paint(s_second);
    s_pairs++;
    s_first = s_second = -1;
    if (s_pairs >= s_nSets) s_doneAt = s_now + ADMIRE_MS;
  } else {
    s_turnBackAt = s_now + MEM_MISMATCH_MS;
  }
}

}  // namespace

void start(lv_obj_t* screen, const PartSet* const* sets, int nSets, uint32_t now, uint32_t seed) {
  if (s_panel) stop();
  if (nSets <= 0) return;
  uint8_t pick[16];
  const int total = nSets > 16 ? 16 : nSets;
  for (int i = 0; i < total; i++) pick[i] = (uint8_t)i;
  play::shuffle(pick, total, seed);
  s_nSets = total < MEM_PAIRS ? total : MEM_PAIRS;
  for (int i = 0; i < s_nSets; i++) s_sets[i] = sets[pick[i]];
  uint8_t deck[N];
  const int cards = s_nSets * 2;
  for (int i = 0; i < cards; i++) deck[i] = (uint8_t)(i / 2);
  play::shuffle(deck, cards, seed * 2654435761u + 7);

  s_panel = draw::obj(screen, 0, 0, 320, 240);
  lv_obj_add_flag(s_panel, LV_OBJ_FLAG_CLICKABLE);              // absorbs taps on the scene underneath
  lv_obj_add_style(s_panel, &theme::pickerPanel, 0);
  lv_obj_t* title = lv_label_create(s_panel);
  lv_obj_set_style_text_font(title, theme::font20(), 0);
  lv_label_set_text(title, tr(TextId::PlayMemory));
  lv_obj_set_pos(title, 12, 12);

  for (int i = 0; i < N; i++) {
    s_face[i] = s_back[i] = s_spark[i] = nullptr;
    s_state[i] = DOWN;
    if (i >= cards) { s_card[i] = nullptr; continue; }
    s_kind[i] = deck[i];
    const int col = i % MEM_COLS, row = i / MEM_COLS;
    lv_obj_t* c = draw::obj(s_panel, GRID_X + col * (MEM_CARD_W + GAP), GRID_Y + row * (MEM_CARD_H + GAP), MEM_CARD_W, MEM_CARD_H);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(c, 10, 0);
    lv_obj_set_style_border_width(c, 2, 0);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(c, onCard, LV_EVENT_PRESSED, (void*)(intptr_t)i);
    s_card[i] = c;
    lv_obj_t* b = lv_image_create(c);                           // the card back: one star
    lv_obj_remove_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_image_set_src(b, &icon_p_star);
    lv_obj_align(b, LV_ALIGN_CENTER, 0, 0);
    s_back[i] = b;
    paint(i);
  }
  s_first = s_second = -1;
  s_turnBackAt = s_doneAt = 0;
  s_pairs = 0;
  s_now = now;
  s_active = true;
}

bool tick(uint32_t now) {
  if (!s_active) return false;
  s_now = now;
  if (s_turnBackAt && (int32_t)(now - s_turnBackAt) >= 0) {
    s_turnBackAt = 0;
    if (s_first >= 0) { s_state[s_first] = DOWN; paint(s_first); }
    if (s_second >= 0) { s_state[s_second] = DOWN; paint(s_second); }
    s_first = s_second = -1;
  }
  return s_doneAt && (int32_t)(now - s_doneAt) >= 0;
}

void stop() {
  s_active = false;
  if (s_panel) lv_obj_delete(s_panel);
  s_panel = nullptr;
  s_first = s_second = -1;
  s_turnBackAt = 0;
}

#if defined(SIM_DEBUG) || defined(DEBUG_KEYS)
void debugTap(int idx) {
  if (s_card[idx]) lv_obj_send_event(s_card[idx], LV_EVENT_PRESSED, nullptr);
}
void debugSolve(int pairs) {
  for (int k = 0; k < pairs && k < s_nSets; k++)
    for (int i = 0; i < N; i++) if (s_card[i] && s_kind[i] == k) debugTap(i);
}
#endif

int pairsFound() { return s_pairs; }
bool complete() { return s_nSets > 0 && s_pairs >= s_nSets; }
bool active() { return s_active; }

}  // namespace memory_game
