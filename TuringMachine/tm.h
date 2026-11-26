#ifndef TM_H
#define TM_H

#include "util.h"

class ShiftRegister {
 public:
  enum InputBit {
    NONE = -1,
    ZERO = 0,
    ONE,
  };

  ShiftRegister(uint32_t size): length_(size), bits_(nullptr),
    initialized_(false) {
    if (length_ < 8) {
      LOG_FATAL("Length %d is below 8", length_);
    }
  }

  bool Init() {
    auto num_bytes = length_ * sizeof(bool);
    bits_ = static_cast<bool *>(malloc(num_bytes));
    if (bits_ == nullptr) {
      LOG_ERROR("Can't allocate %d bytes", num_bytes);
    } else {
      initialized_ = true;
    }
    return initialized_;
  }

  void Cycle(InputBit written_bit) {
    bool last_bit = Shift();
    bool value_to_write = false;
    if (written_bit != NONE) {
      value_to_write = written_bit;
    } else {
      value_to_write = (Chance(0) ? last_bit : ! last_bit);
    }
    bits_[0] = value_to_write;
  }

  int ConverValue() {
    int output = 0;
    for (int i = 0; i < 8; i++) {
      output += (1 << i) * (bits_[i] ? 1 : 0);
    }
    return output;
  }

 private:
  uint32_t length_;
  bool *bits_;			// No efficient but it doesn't matter
  bool initialized_;

  // Shit the content of the register right and return the bit that
  // was pushed out.
  bool Shift() {
    bool last = bits_[length_-1];
    memcpy(&bits_[1], &bits_, length_ - 1);
    return last;
  }

  // Return true if we picked a number above threshold
  bool Chance(int threshold) {
    return rand() > threshold;
  }
  
};

#endif  // TM_H
