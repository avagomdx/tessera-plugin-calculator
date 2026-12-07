#pragma once
#include "esphome/core/component.h"
#include "esphome/components/smart_display/plugin_api.h"
#include <string>
#include <vector>

namespace esphome::calculator {

// The sums: numbers and the operators between them, worked out with × and ÷ before + and −. Keys are characters:
// '0' to '9', ',' (the decimal mark), '+', '-', '*', '/', '=', '%', 'C' (clear) and '<' (take one back).
class Engine {
 public:
  void press(char key);
  // The large number: what is typed, or the result.
  std::string value(const std::string &mark) const;
  // The sum over it, as far as it is typed ("12,5 × 3 +"), or the whole sum after = ("12,5 × 3 =").
  std::string sum(const std::string &mark, const char *const signs[4]) const;
  bool failed() const { return failed_; }
  bool has_result() const { return done_; }
  // The operator just pressed, while the next number is not yet typed ('+', '-', '*' or '/'); 0 for none.
  char pending() const { return !done_ && entry_.empty() && !ops_.empty() ? ops_.back() : 0; }

  static std::string format(double v, const std::string &mark);

 private:
  void clear();
  bool evaluate(double *out) const;
  static std::string raw(double v);
  static char sign_index(char op);

  std::vector<double> numbers_;
  std::vector<char> ops_;
  std::string entry_;     // the number being typed, with '.' as its decimal point
  bool done_ = false;     // = was pressed: the next digit starts a new sum, an operator goes on from the result
  bool failed_ = false;   // divided by zero
  double result_ = 0;
  std::string last_sum_;  // the sum the result came from, with its operators as indexes into the signs
};

// The plugin: a tile ("calculator") that opens the calculator over the page (the card "pad"), or is the calculator
// itself on a whole page. Tile and card share one sum, so closing the card keeps it.
class Pad;

class Calculator : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  Engine &engine() { return engine_; }

  // A key lights up when it is tapped, as on a phone, and goes back a moment later (the next interval, a quarter of a
  // second on): the pad that lit one says so, and says when it goes away.
  void lit(Pad *pad, uint32_t now_ms) {
    lit_ = pad;
    lit_ms_ = now_ms;
  }
  void forget(Pad *pad) {
    if (lit_ == pad) lit_ = nullptr;
  }
  void on_interval(uint32_t now_ms) override;

 private:
  Engine engine_;
  Pad *lit_ = nullptr;
  uint32_t lit_ms_ = 0;
};

}  // namespace esphome::calculator
