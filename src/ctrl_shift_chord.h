#pragma once

#include "im/im.h"

namespace areca {

// Nhận ra phím tắt nhấn rồi nhả Ctrl và Shift mà không kèm phím nào khác.
// Ctrl+Shift+T hay Ctrl+Shift+C là phím tắt của ứng dụng nên không tính.
class CtrlShiftChord final {
public:
  // Trả về true ở lần nhả phím bổ trợ đầu tiên kết thúc phím tắt.
  bool feed(im::KeySym sym, im::KeyStates states, bool isRelease) {
    const bool ctrl = sym == im::Key_Control_L || sym == im::Key_Control_R;
    const bool shift = sym == im::Key_Shift_L || sym == im::Key_Shift_R;
    if (isRelease) {
      const bool fired = (ctrl || shift) && armed_;
      if (ctrl || shift) {
        armed_ = false;
      }
      return fired;
    }
    const bool otherHeld =
        (ctrl || shift) &&
        states.test(ctrl ? im::KeyState::Shift : im::KeyState::Ctrl);
    const bool held =
        states.testAny(im::KeyStates{im::KeyState::Ctrl, im::KeyState::Shift});
    if (otherHeld && !states.testAny(im::KeyStates{im::KeyState::Alt,
                                                   im::KeyState::Super})) {
      armed_ = true;
    } else if (!(ctrl || shift) || !held) {
      // Phím khác chen vào là phím tắt của ứng dụng; nhấn lại từ đầu thì bỏ
      // lượt cũ.
      armed_ = false;
    }
    return false;
  }

private:
  bool armed_ = false;
};

} // namespace areca
