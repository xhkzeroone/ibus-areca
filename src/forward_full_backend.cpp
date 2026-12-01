#include "forward_full_backend.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "im/im.h"

namespace areca {

namespace {

void tapKey(im::InputContext &inputContext, const im::Key &key) {
  inputContext.forwardKey(key, false);
  inputContext.forwardKey(key, true);
}

bool typeText(im::InputContext &inputContext, std::string_view text) {
  const std::string owned(text);
  const im::utf8::UTF8CharIterator end(owned.end(), owned.end());
  for (im::utf8::UTF8CharIterator it(owned.begin(), owned.end()); it != end;
       ++it) {
    const im::KeySym sym = im::Key::keySymFromUnicode(*it);
    if (sym == im::Key_None) {
      return false;
    }
    tapKey(inputContext, im::Key(sym));
  }
  return true;
}

} // namespace

ForwardFullBackend::ForwardFullBackend(DebugProvider debugProvider)
    : debugProvider_(std::move(debugProvider)) {}

ApplyStatus ForwardFullBackend::apply(im::InputContext &inputContext,
                                      const RewritePlan &plan,
                                      RewriteDone /*onDone*/) {
  if (!plan.transactionId || !im::utf8::validate(plan.commitText)) {
    return ApplyStatus::Failed;
  }

  if (debugProvider_()) {
    ARECA_INFO() << "areca: forward-full start tx=" << plan.transactionId
                 << " backspaces=" << plan.backspaceCount
                 << " marker=" << plan.typeMarker
                 << " commit=" << plan.commitText;
  }

  // Gõ marker trước để ô nhập bỏ vùng chọn hay gợi ý tự hoàn thành đang mở.
  // Số Backspace của plan đã tính cả marker nên nó bị xoá cùng từ cũ.
  if (plan.typeMarker && !typeText(inputContext, kRewriteMarker)) {
    return ApplyStatus::Failed;
  }
  const im::Key backspace(im::Key_BackSpace);
  for (uint32_t i = 0; i < plan.backspaceCount; ++i) {
    tapKey(inputContext, backspace);
  }
  if (!typeText(inputContext, plan.commitText)) {
    ARECA_ERROR() << "areca: forward-full no keysym tx=" << plan.transactionId
                  << " commit=" << plan.commitText;
    return ApplyStatus::Failed;
  }

  if (debugProvider_()) {
    ARECA_INFO() << "areca: forward-full complete tx=" << plan.transactionId;
  }
  return ApplyStatus::Completed;
}

} // namespace areca
