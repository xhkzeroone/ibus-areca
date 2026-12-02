#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "im/im.h"

#include "forward_full_backend.h"

namespace {

using areca::im::Key;

class TestInputContext final : public areca::im::InputContext {
public:
  TestInputContext(areca::im::InputContextManager &manager,
                   std::vector<areca::im::KeySym> &keys,
                   std::vector<std::string> &commits)
      : areca::im::InputContext(manager, "jetbrains-test"), keys_(keys),
        commits_(commits) {}
  ~TestInputContext() override { destroy(); }

  void commitStringImpl(const std::string &text) override {
    commits_.push_back(text);
  }
  void deleteSurroundingTextImpl(int, unsigned int) override {
    commits_.emplace_back("delete-surrounding");
  }
  void forwardKeyImpl(const areca::im::ForwardKeyEvent &event) override {
    if (!event.isRelease()) {
      keys_.push_back(event.rawKey().sym());
    }
  }
  void updatePreeditImpl() override {}

private:
  std::vector<areca::im::KeySym> &keys_;
  std::vector<std::string> &commits_;
};

areca::im::KeySym sym(uint32_t codepoint) {
  return Key::keySymFromUnicode(codepoint);
}

} // namespace

int main() {
  areca::im::InputContextManager manager;
  std::vector<areca::im::KeySym> keys;
  std::vector<std::string> commits;
  TestInputContext inputContext(manager, keys, commits);
  areca::ForwardFullBackend backend([]() { return false; });
  const auto backspace = areca::im::Key_BackSpace;

  // Marker, Backspace rồi chữ mới đều đi qua forwardKey theo đúng thứ tự, không
  // có commitString nào.
  areca::RewritePlan plan;
  plan.transactionId = 1;
  plan.backspaceCount = 2;
  plan.typeMarker = true;
  plan.commitText = "Ấy";
  bool doneCalled = false;
  const auto status =
      backend.apply(inputContext, plan, [&](uint64_t, areca::RewriteOutcome) {
        doneCalled = true;
      });
  assert(status == areca::ApplyStatus::Completed);
  assert(!doneCalled);
  assert(keys ==
         std::vector<areca::im::KeySym>(
             {sym(0x00B7), backspace, backspace, sym(0x1EA4), sym('y')}));
  assert(commits.empty());

  // Không gõ marker thì chỉ gửi đúng số Backspace của plan.
  keys.clear();
  plan.transactionId = 2;
  plan.backspaceCount = 1;
  plan.typeMarker = false;
  plan.commitText = "ự";
  assert(backend.apply(inputContext, plan, {}) ==
         areca::ApplyStatus::Completed);
  assert(keys == std::vector<areca::im::KeySym>({backspace, sym(0x1EF1)}));

  // transactionId bằng 0 thì từ chối và không gửi phím nào.
  keys.clear();
  plan.transactionId = 0;
  assert(backend.apply(inputContext, plan, {}) == areca::ApplyStatus::Failed);
  assert(keys.empty());
  assert(commits.empty());

  std::cout << "ForwardFullBackend test passed\n";
  return 0;
}
