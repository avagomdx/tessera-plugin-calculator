#include "calculator.h"
#include "esphome/core/hal.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace esphome::calculator {

using tessera::Font;
using tessera::Tone;
namespace ui = tessera::ui;

// ---- The sums ----

static constexpr size_t MAX_DIGITS = 12;

void Engine::clear() {
  numbers_.clear();
  ops_.clear();
  entry_.clear();
  done_ = failed_ = false;
  result_ = 0;
  last_sum_.clear();
}

// A number as typed: "%.12g" without a zone, with '.' as its point.
std::string Engine::raw(double v) {
  char text[32];
  snprintf(text, sizeof text, "%.12g", v);
  return text;
}

char Engine::sign_index(char op) { return op == '+' ? 0 : op == '-' ? 1 : op == '*' ? 2 : 3; }

// A result for people: at most ten significant digits, the decimal mark of the screen's language, and a power of ten
// only for very large or very small numbers.
std::string Engine::format(double v, const std::string &mark) {
  if (!std::isfinite(v)) return "";
  if (std::fabs(v) < 1e-12) v = 0;
  char text[32];
  if (v != 0 && (std::fabs(v) >= 1e12 || std::fabs(v) < 1e-6)) snprintf(text, sizeof text, "%.6g", v);
  else snprintf(text, sizeof text, "%.10g", v);
  std::string out = text;
  const size_t dot = out.find('.');
  if (dot != std::string::npos) out.replace(dot, 1, mark);
  return out;
}

bool Engine::evaluate(double *out) const {
  if (numbers_.empty()) return false;
  // × and ÷ first, then + and − from left to right.
  std::vector<double> terms{numbers_[0]};
  std::vector<char> adds;
  for (size_t i = 0; i < ops_.size() && i + 1 < numbers_.size(); i++) {
    const char op = ops_[i];
    const double n = numbers_[i + 1];
    if (op == '*') {
      terms.back() *= n;
    } else if (op == '/') {
      if (n == 0) return false;
      terms.back() /= n;
    } else {
      adds.push_back(op);
      terms.push_back(n);
    }
  }
  double total = terms[0];
  for (size_t i = 0; i < adds.size(); i++) total = adds[i] == '+' ? total + terms[i + 1] : total - terms[i + 1];
  if (!std::isfinite(total)) return false;
  *out = total;
  return true;
}

void Engine::press(char key) {
  if (key == 'C') {
    clear();
    return;
  }
  if (failed_) clear();
  if ((key >= '0' && key <= '9') || key == ',') {
    if (done_) clear();
    if (key == ',') {
      if (entry_.empty()) entry_ = "0";
      if (entry_.find('.') == std::string::npos) entry_ += '.';
      return;
    }
    const size_t digits = std::count_if(entry_.begin(), entry_.end(), [](char c) { return c >= '0' && c <= '9'; });
    if (digits >= MAX_DIGITS) return;
    if (entry_ == "0") entry_.clear();
    entry_ += key;
    return;
  }
  if (key == '+' || key == '-' || key == '*' || key == '/') {
    if (done_) {
      const double r = result_;
      clear();
      numbers_.push_back(r);
    } else if (!entry_.empty()) {
      numbers_.push_back(strtod(entry_.c_str(), nullptr));
      entry_.clear();
    } else if (!ops_.empty() && ops_.size() == numbers_.size()) {
      ops_.back() = key;  // another operator: it takes the place of the last one
      return;
    } else if (numbers_.empty()) {
      numbers_.push_back(0);
    }
    ops_.push_back(key);
    return;
  }
  if (key == '%') {
    if (done_) {
      result_ /= 100;
    } else if (!entry_.empty()) {
      entry_ = raw(strtod(entry_.c_str(), nullptr) / 100);
    }
    return;
  }
  if (key == '<') {
    if (done_) {
      clear();
    } else if (!entry_.empty()) {
      entry_.pop_back();
      if (entry_ == "-" || entry_ == "0") entry_.clear();
    } else if (!ops_.empty() && ops_.size() == numbers_.size()) {
      ops_.pop_back();
      entry_ = raw(numbers_.back());
      numbers_.pop_back();
    }
    return;
  }
  if (key == '=') {
    if (done_) return;
    if (!entry_.empty()) {
      numbers_.push_back(strtod(entry_.c_str(), nullptr));
      entry_.clear();
    } else if (!ops_.empty() && ops_.size() == numbers_.size()) {
      ops_.pop_back();  // "12 ×" and =: the sum without its last operator
    }
    if (numbers_.empty()) return;
    // The sum as it was, for the line over the result.
    last_sum_.clear();
    for (size_t i = 0; i < numbers_.size(); i++) {
      if (i) last_sum_ += static_cast<char>('0' + sign_index(ops_[i - 1]));
      last_sum_ += '#' + raw(numbers_[i]) + '#';
    }
    double r = 0;
    failed_ = !evaluate(&r);
    result_ = failed_ ? 0 : r;
    done_ = true;
    numbers_.clear();
    ops_.clear();
  }
}

std::string Engine::value(const std::string &mark) const {
  if (failed_) return "";
  if (done_) return format(result_, mark);
  if (!entry_.empty()) {
    std::string out = entry_;
    const size_t dot = out.find('.');
    if (dot != std::string::npos) out.replace(dot, 1, mark);
    return out;
  }
  if (!numbers_.empty()) return format(numbers_.back(), mark);
  return "0";
}

std::string Engine::sum(const std::string &mark, const char *const signs[4]) const {
  std::string out;
  if (done_) {
    // last_sum_: numbers between '#', operators as '0' to '3'.
    bool in_number = false;
    std::string number;
    for (char c : last_sum_) {
      if (c == '#') {
        if (in_number) out += format(strtod(number.c_str(), nullptr), mark);
        number.clear();
        in_number = !in_number;
      } else if (in_number) {
        number += c;
      } else {
        out += std::string(" ") + signs[c - '0'] + " ";
      }
    }
    return out + " =";
  }
  for (size_t i = 0; i < numbers_.size(); i++) {
    if (i) out += " ";
    out += format(numbers_[i], mark);
    if (i < ops_.size()) out += std::string(" ") + signs[static_cast<int>(sign_index(ops_[i]))];
  }
  return out;
}

// ---- The keys ----

enum class Kind : uint8_t { DIGIT, FUNCTION, OPERATOR, EQUALS };

struct KeySpec {
  char key;
  Kind kind;
  int col, row, span;
};

// Four columns, five rows: C ⌫ % ÷ / 7 8 9 × / 4 5 6 − / 1 2 3 + / 0 (two wide) , =
static const KeySpec KEYS[] = {
    {'C', Kind::FUNCTION, 0, 0, 1}, {'<', Kind::FUNCTION, 1, 0, 1}, {'%', Kind::FUNCTION, 2, 0, 1},
    {'/', Kind::OPERATOR, 3, 0, 1}, {'7', Kind::DIGIT, 0, 1, 1},    {'8', Kind::DIGIT, 1, 1, 1},
    {'9', Kind::DIGIT, 2, 1, 1},    {'*', Kind::OPERATOR, 3, 1, 1}, {'4', Kind::DIGIT, 0, 2, 1},
    {'5', Kind::DIGIT, 1, 2, 1},    {'6', Kind::DIGIT, 2, 2, 1},    {'-', Kind::OPERATOR, 3, 2, 1},
    {'1', Kind::DIGIT, 0, 3, 1},    {'2', Kind::DIGIT, 1, 3, 1},    {'3', Kind::DIGIT, 2, 3, 1},
    {'+', Kind::OPERATOR, 3, 3, 1}, {'0', Kind::DIGIT, 0, 4, 2},    {',', Kind::DIGIT, 2, 4, 1},
    {'=', Kind::EQUALS, 3, 4, 1},
};
static constexpr int KEY_COUNT = sizeof KEYS / sizeof KEYS[0];

// The calculator drawn in a room: the sum and the large number at the top, right-aligned, and the keys under them.
// The tile of a whole page and the card both draw one.
class Pad {
 public:
  explicit Pad(Calculator *plugin) : plugin_(plugin) {}
  ~Pad() { plugin_->forget(this); }

  // A tap on a key: its sum goes on, and the key lights up until the plugin's next interval.
  char press(int x, int y) {
    for (int i = 0; i < KEY_COUNT; i++) {
      const Key &k = keys_[i];
      if (x >= k.x && x < k.x + k.w && y >= k.y && y < k.y + k.h) {
        plugin_->engine().press(KEYS[i].key);
        lit_ = i;
        plugin_->lit(this, millis());
        paint();
        return KEYS[i].key;
      }
    }
    return 0;
  }
  void unlight() {
    lit_ = -1;
    colour_keys();
  }

  void create(lv_obj_t *parent, int width, int height) {
    w_ = width;
    h_ = height;
    // As on an iPhone: round keys with room between them, dark grey digits, light grey functions, orange operators.
    gap_ = ui::px(ui::large() ? 10 : 6);
    mark_ = plugin_->text("decimal_mark");
    if (mark_.empty()) mark_ = ",";
    // The signs as the screen's fonts have them, with plain ones where they do not.
    const char *fancy[4] = {"+", "−", "×", "÷"};
    const char *plain[4] = {"+", "-", "x", "/"};
    for (int i = 0; i < 4; i++) signs_[i] = ui::covers(fancy[i], Font::HEADLINE) ? fancy[i] : plain[i];

    const int sum_h = ui::line_height(Font::BODY_LARGE);
    const int value_h = std::max(ui::line_height(Font::DIGITS), ui::line_height(Font::VALUE));
    display_h_ = std::min(sum_h + value_h + gap_, h_ * 2 / 5);
    // The five rows of keys always fit: when keys of a comfortable height (7 mm) leave too little room, the display
    // gives way first (down to one line of the smallest number face), then the keys get lower.
    const int keys_room = 5 * ui::mm(7) + 5 * gap_;
    if (h_ - display_h_ < keys_room)
      display_h_ = std::max(ui::line_height(Font::TITLE), std::min(display_h_, h_ - keys_room));
    show_sum_ = display_h_ >= sum_h + ui::line_height(Font::TITLE);
    sum_ = ui::label(parent, Font::BODY_LARGE, theme::MUTED);
    lv_obj_set_size(sum_, w_, sum_h);
    lv_obj_set_style_text_align(sum_, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(sum_, 0, 0);
    if (!show_sum_) lv_obj_add_flag(sum_, LV_OBJ_FLAG_HIDDEN);
    value_ = ui::label(parent, Font::DIGITS, theme::INK);
    lv_obj_set_width(value_, w_);
    lv_obj_set_style_text_align(value_, LV_TEXT_ALIGN_RIGHT, 0);

    const int top = display_h_ + gap_;
    kw_ = std::max(1, (w_ - 3 * gap_) / 4);
    kh_ = std::max(1, (h_ - top - 4 * gap_) / 5);
    // Round keys when the room is near square for them; on a wide, low room capsules (as on a phone turned on its side).
    int left = 0;
    if (kh_ * 6 >= kw_ * 5) {
      kw_ = kh_ = std::min(kw_, kh_);
      left = (w_ - 4 * kw_ - 3 * gap_) / 2;
    }
    for (int i = 0; i < KEY_COUNT; i++) {
      const KeySpec &s = KEYS[i];
      Key &k = keys_[i];
      k.x = left + s.col * (kw_ + gap_);
      k.y = top + s.row * (kh_ + gap_);
      k.w = s.span * kw_ + (s.span - 1) * gap_;
      k.h = kh_;
      k.block = ui::block(parent, theme::RAISED);
      lv_obj_set_pos(k.block, k.x, k.y);
      lv_obj_set_size(k.block, k.w, k.h);
      lv_obj_set_style_radius(k.block, LV_RADIUS_CIRCLE, 0);  // circles, a capsule for the wide 0
      ui::takes_taps(k.block);
      const Font face = s.kind == Kind::FUNCTION && s.key != '%' ? Font::BODY_LARGE : Font::HEADLINE;
      k.label = ui::label(parent, face, theme::INK);
      // The wide 0 has its digit over the first column, as on a phone.
      lv_obj_set_size(k.label, s.span > 1 ? kw_ : k.w, ui::line_height(face));
      lv_obj_set_style_text_align(k.label, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_pos(k.label, k.x, k.y + (k.h - ui::line_height(face)) / 2);
      ui::set_text(k.label, face_of(s.key));
    }
    paint();
  }

  // The key under a point of the room, 0 for none.
  char key_at(int x, int y) const {
    for (int i = 0; i < KEY_COUNT; i++) {
      const Key &k = keys_[i];
      if (x >= k.x && x < k.x + k.w && y >= k.y && y < k.y + k.h) return KEYS[i].key;
    }
    return 0;
  }

  bool on_key_row(int y) const { return y >= display_h_; }

  void paint() {
    Engine &e = plugin_->engine();
    ui::set_text(sum_, e.sum(mark_, signs_));
    const std::string value = e.failed() ? plugin_->text("error") : e.value(mark_);
    // The largest face the number fits in, in width and in the display's height (under the sum when it shows).
    const int room = display_h_ - (show_sum_ ? ui::line_height(Font::BODY_LARGE) : 0);
    Font face = Font::TITLE;
    for (Font f : {Font::DIGITS, Font::VALUE, Font::HEADLINE, Font::TITLE})
      if (ui::covers(value, f) && ui::text_width(value, f) <= w_ && ui::line_height(f) <= room) {
        face = f;
        break;
      }
    ui::set_font(value_, face);
    ui::set_text(value_, value);
    const int vh = ui::line_height(face);
    lv_obj_set_height(value_, vh);
    lv_obj_set_pos(value_, 0, std::max(0, display_h_ - vh));
    lv_obj_set_pos(sum_, 0, std::max(0, display_h_ - vh - ui::line_height(Font::BODY_LARGE)));
    ui::set_tone(value_, e.failed() ? Tone::ALERT : Tone::NORMAL, theme::INK);
    colour_keys();
  }

  void on_theme() {
    ui::set_color(sum_, theme::MUTED);
    paint();
  }

 private:
  struct Key {
    int x = 0, y = 0, w = 0, h = 0;
    lv_obj_t *block{}, *label{};
  };

  // The colours of an iPhone's calculator, dark in both looks (theme roles that keep their colour): dark grey digits
  // with white, light grey functions with black, orange operators with white. The operator just pressed turns white
  // with orange, until the next number is typed.
  void colour_keys() {
    const lv_color_t DIGIT = ui::color(theme::BUTTON_DARK), FUNCTION = ui::color(theme::CAMERA_NOTE),
                     ORANGE = ui::color(theme::ENERGY_SOLAR), WHITE = ui::color(theme::ON_ACCENT),
                     BLACK = ui::color(theme::QR_DARK);
    const char pending = plugin_->engine().pending();
    for (int i = 0; i < KEY_COUNT; i++) {
      lv_color_t fill = DIGIT, ink = WHITE;
      switch (KEYS[i].kind) {
        case Kind::FUNCTION: fill = FUNCTION, ink = BLACK; break;
        case Kind::OPERATOR:
          if (KEYS[i].key == pending) fill = WHITE, ink = ORANGE;
          else fill = ORANGE;
          break;
        case Kind::EQUALS: fill = ORANGE; break;
        default: break;
      }
      // The key just tapped, lighter: a lighter grey for a digit or a function, a light amber for an operator.
      if (i == lit_) {
        switch (KEYS[i].kind) {
          case Kind::FUNCTION: fill = ui::color(theme::KNOB); break;
          case Kind::OPERATOR:
          case Kind::EQUALS: fill = ui::color(theme::MARK_AMBER); break;
          default: fill = ui::color(theme::BUTTON_DARK_PRESSED); break;
        }
      }
      lv_obj_set_style_bg_color(keys_[i].block, fill, 0);
      lv_obj_set_style_bg_opa(keys_[i].block, LV_OPA_COVER, 0);
      lv_obj_set_style_text_color(keys_[i].label, ink, 0);
    }
  }

  std::string face_of(char key) const {
    switch (key) {
      case '+': return signs_[0];
      case '-': return signs_[1];
      case '*': return signs_[2];
      case '/': return signs_[3];
      case '<': {
        const std::string back = plugin_->text("key_back");
        return ui::covers(back, Font::BODY_LARGE) ? back : std::string("<");
      }
      case 'C': return plugin_->text("key_clear");
      case ',': return mark_;
      default: return std::string(1, key);
    }
  }

  Calculator *plugin_;
  int w_ = 0, h_ = 0, gap_ = 0, display_h_ = 0, kw_ = 0, kh_ = 0, lit_ = -1;
  bool show_sum_ = true;
  std::string mark_;
  const char *signs_[4] = {"+", "-", "x", "/"};
  Key keys_[KEY_COUNT];
  lv_obj_t *sum_{}, *value_{};
};

// ---- The tile ----
//
// On the whole page: the calculator itself. Smaller: its name and the last result (or what is typed), and a tap opens
// the calculator over the page.

class CalculatorTile : public tessera::Tile {
 public:
  explicit CalculatorTile(Calculator *plugin) : plugin_(plugin), pad_(plugin) {}

  void create(const tessera::TileContext &c) override {
    full_ = c.full;
    tile_ = c.tile;
    if (full_) {
      pad_.create(c.parent, c.width, c.height);
      return;
    }
    w_ = c.width;
    h_ = c.height;
    name_ = ui::label(c.parent, Font::TITLE, theme::MUTED);
    lv_obj_set_size(name_, w_, ui::line_height(Font::TITLE));
    lv_obj_set_pos(name_, 0, 0);
    ui::set_text(name_, c.name && *c.name ? std::string(c.name) : std::string(plugin_->text("tile_name")));
    value_ = ui::label(c.parent, Font::VALUE, theme::INK);
    lv_obj_set_width(value_, w_);
    lv_obj_set_style_text_align(value_, LV_TEXT_ALIGN_RIGHT, 0);
    hint_ = ui::label(c.parent, Font::BODY, theme::MUTED);
    lv_obj_set_size(hint_, w_, ui::line_height(Font::BODY));
    lv_obj_set_pos(hint_, 0, h_ - ui::line_height(Font::BODY));
    ui::set_text(hint_, plugin_->text("tap_to_open"));
    const bool room = ui::line_height(Font::TITLE) + ui::line_height(Font::VALUE) + ui::line_height(Font::BODY) <= h_;
    if (!room) lv_obj_add_flag(hint_, LV_OBJ_FLAG_HIDDEN);
  }

  void on_tick(uint32_t) override {
    if (full_) {
      pad_.paint();
      return;
    }
    std::string mark = plugin_->text("decimal_mark");
    if (mark.empty()) mark = ",";
    Engine &e = plugin_->engine();
    const std::string value = e.failed() ? plugin_->text("error") : e.value(mark);
    Font face = Font::BODY_LARGE;
    for (Font f : {Font::DIGITS, Font::VALUE, Font::HEADLINE, Font::TITLE})
      if (ui::covers(value, f) && ui::text_width(value, f) <= w_ &&
          ui::line_height(f) <= h_ - ui::line_height(Font::TITLE)) {
        face = f;
        break;
      }
    ui::set_font(value_, face);
    ui::set_text(value_, value);
    const int vh = ui::line_height(face);
    lv_obj_set_height(value_, vh);
    lv_obj_set_pos(value_, 0, ui::line_height(Font::TITLE) + std::max(0, (h_ - ui::line_height(Font::TITLE) - vh) / 2));
  }

  void on_theme() override {
    if (full_) {
      pad_.on_theme();
      return;
    }
    ui::set_color(name_, theme::MUTED);
    ui::set_color(value_, theme::INK);
    ui::set_color(hint_, theme::MUTED);
  }

  // Fast taps on a key all count: 2, 2, 2 is 222.
  bool tap_repeats() override { return full_; }

  void on_tap() override {
    if (!full_) {
      tessera::open_card(plugin_->plugin_id(), "pad", "", tile_, plugin_->text("tile_name"));
      return;
    }
    const auto at = tessera::tap_point();
    pad_.press(at.x, at.y);
  }

 private:
  Calculator *plugin_;
  Pad pad_;
  bool full_ = false;
  int tile_ = -1, w_ = 0, h_ = 0;
  lv_obj_t *name_{}, *value_{}, *hint_{};
};

// ---- The card: the calculator over the page ----

class PadCard : public tessera::Card {
 public:
  explicit PadCard(Calculator *plugin) : plugin_(plugin), pad_(plugin) {}

  void open(const tessera::CardContext &c) override { pad_.create(c.parent, c.width, c.height); }
  void on_theme() override { pad_.on_theme(); }
  bool tap_repeats() override { return true; }
  void on_tap() override {
    const auto at = tessera::tap_point();
    if (!pad_.press(at.x, at.y)) return;
    tessera::refresh();  // the tile shows the new number when the card closes
  }

 private:
  Calculator *plugin_;
  Pad pad_;
};

void Calculator::on_interval(uint32_t now_ms) {
  if (lit_ && now_ms - lit_ms_ >= 150) {
    Pad *pad = lit_;
    lit_ = nullptr;
    pad->unlight();
  }
}

void Calculator::setup() {
  add_tile("calculator", [this]() { return new CalculatorTile(this); });
  add_card("pad", [this]() { return new PadCard(this); });
}

}  // namespace esphome::calculator
