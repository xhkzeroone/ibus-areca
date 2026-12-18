#pragma once

#include <string>
#include <utility>
#include <vector>

#include "im/config.h"
#include "im/im.h"

namespace areca {

enum class PresentationMode { Rewrite, Preedit, Redirect };
ARECA_CONFIG_ENUM_NAME(PresentationMode, N_("Rewrite trực tiếp"), N_("Preedit"),
                       N_("Redirect (EN)"));

enum class SpellcheckMode { Off, Basic, Realtime };
ARECA_CONFIG_ENUM_NAME(SpellcheckMode, N_("Không kiểm tra (Tắt)"),
                       N_("Khôi phục từ sau khi gõ xong"),
                       N_("Khôi phục từ ngay trong lúc gõ"));

enum class MacroBypassModifier { Disabled, Shift, Control, Alt, Super };
ARECA_CONFIG_ENUM_NAME(MacroBypassModifier, N_("Tắt"), N_("Shift"), N_("Ctrl"),
                       N_("Alt"), N_("Super"));

inline bool isMacroBypassSpace(const im::Key &key,
                               MacroBypassModifier modifier) {
  const auto normalized = key.normalize();
  if (normalized.sym() != im::Key_space &&
      normalized.sym() != im::Key_KP_Space) {
    return false;
  }
  const auto states = normalized.states();
  const bool shift = states.test(im::KeyState::Shift);
  const bool control = states.test(im::KeyState::Ctrl);
  const bool alt = states.test(im::KeyState::Alt);
  const bool super =
      states.test(im::KeyState::Super) || states.test(im::KeyState::Meta) ||
      states.test(im::KeyState::Hyper) || states.test(im::KeyState::Super2) ||
      states.test(im::KeyState::Hyper2);
  switch (modifier) {
  case MacroBypassModifier::Shift:
    return shift && !control && !alt && !super;
  case MacroBypassModifier::Control:
    return control && !shift && !alt && !super;
  case MacroBypassModifier::Alt:
    return alt && !shift && !control && !super;
  case MacroBypassModifier::Super:
    return super && !shift && !control && !alt;
  case MacroBypassModifier::Disabled:
    return false;
  }
  return false;
}

struct StringListAnnotation : public im::EnumAnnotation {
  void setList(std::vector<std::string> list) { list_ = std::move(list); }

  // im::Option gọi annotation theo kiểu tĩnh nên che hàm của lớp cha là chủ
  // ý, không cần virtual.
  // NOLINTNEXTLINE(bugprone-derived-method-shadowing-base-method)
  void dumpDescription(im::RawConfig &config) const {
    im::EnumAnnotation::dumpDescription(config);
    for (size_t i = 0; i < list_.size(); ++i) {
      config.setValueByPath("Enum/" + std::to_string(i), list_[i]);
    }
  }

private:
  std::vector<std::string> list_;
};

enum class AppBackendMode {
  Auto = 0,
  SurroundingText = 1,
  ShiftSelect = 2,
  Backspace = 3,
  Preedit = 4,
  Redirect = 5,
  // Backspace như trước khi có marker: xoá đúng N, không commit "·".
  BackspaceUnmarked = 6
};
ARECA_CONFIG_ENUM_NAME(AppBackendMode, N_("Tự động"), N_("Surrounding"),
                       N_("Shift select"), N_("Backspace"), N_("Preedit"),
                       N_("Redirect (EN)"), N_("Backspace unmarked"));

inline PresentationMode
presentationModeForAppSetting(AppBackendMode mode, PresentationMode fallback) {
  switch (mode) {
  case AppBackendMode::Preedit:
    return PresentationMode::Preedit;
  case AppBackendMode::Redirect:
    return PresentationMode::Redirect;
  case AppBackendMode::SurroundingText:
  case AppBackendMode::ShiftSelect:
  case AppBackendMode::Backspace:
  case AppBackendMode::BackspaceUnmarked:
    return PresentationMode::Rewrite;
  case AppBackendMode::Auto:
    return fallback;
  }
  return fallback;
}

ARECA_CONFIGURATION(
    AppBackendOverrideEntry,
    im::Option<std::string> appName{this, "AppName", N_("Tên ứng dụng"), ""};
    im::OptionWithAnnotation<AppBackendMode, im::EnumAnnotation> mode{
        this, "Mode", N_("Chế độ / backend"), AppBackendMode::Auto};
    // -1 là dùng giá trị ở cài đặt nâng cao.
    im::HiddenOption<int, im::IntConstrain> backspaceDelayMs{
        this, "BackspaceDelayMs", N_("Delay theo ứng dụng"), -1,
        im::IntConstrain(-1, 1000)};
    im::HiddenOption<int, im::IntConstrain> afterBackspaceWaitMs{
        this, "AfterBackspaceWaitMs", N_("Delay theo ứng dụng"), -1,
        im::IntConstrain(-1, 5000)};
    im::HiddenOption<int, im::IntConstrain> uinputShiftSelectDelayMs{
        this, "UinputShiftSelectDelayMs", N_("Delay theo ứng dụng"), -1,
        im::IntConstrain(-1, 1000)};
    im::HiddenOption<int, im::IntConstrain> afterUinputShiftSelectWaitMs{
        this, "AfterUinputShiftSelectWaitMs", N_("Delay theo ứng dụng"), -1,
        im::IntConstrain(-1, 5000)};
    // Khoá "XTest..." giữ tên cũ để file conf đã lưu vẫn đọc được.
    im::HiddenOption<int, im::IntConstrain> nativeBackspaceDelayMs{
        this, "XTestBackspaceDelayMs", N_("Delay theo ứng dụng"), -1,
        im::IntConstrain(-1, 1000)};
    im::HiddenOption<int, im::IntConstrain> afterNativeBackspaceWaitMs{
        this, "AfterXTestBackspaceWaitMs", N_("Delay theo ứng dụng"), -1,
        im::IntConstrain(-1, 5000)};
    im::HiddenOption<int, im::IntConstrain> postCommitDelayMs{
        this, "PostCommitDelayMs", N_("Delay theo ứng dụng"), -1,
        im::IntConstrain(-1, 5000)};);

ARECA_CONFIGURATION(
    MacroEntry, im::Option<std::string> key{this, "Key", N_("Từ viết tắt"), ""};
    im::Option<std::string> value{this, "Value", N_("Nội dung thay thế"), ""};);

ARECA_CONFIGURATION(
    AppProfilesConfig,
    im::OptionWithAnnotation<std::vector<AppBackendOverrideEntry>,
                             im::ListDisplayOptionAnnotation>
        appOverrides{this,
                     "AppOverrides",
                     N_("Cấu hình chế độ / backend theo ứng dụng"),
                     {},
                     {},
                     {},
                     im::ListDisplayOptionAnnotation("AppName")};);

ARECA_CONFIGURATION(MacroTableConfig,
                    im::OptionWithAnnotation<std::vector<MacroEntry>,
                                             im::ListDisplayOptionAnnotation>
                        macros{this,
                               "Macro",
                               N_("Danh sách macro"),
                               {},
                               {},
                               {},
                               im::ListDisplayOptionAnnotation("Key")};);

ARECA_CONFIGURATION(
    AdvancedConfig,
    im::Option<int, im::IntConstrain> backspaceDelayMs{
        this, "BackspaceDelayMs", N_("Delay giữa các Backspace (ms)"), 1,
        im::IntConstrain(0, 1000)};
    im::HiddenOption<int, im::IntConstrain> uinputBackspaceAckTimeoutMs{
        this, "UinputBackspaceAckTimeoutMs",
        N_("Timeout ACK uinput Backspace (ms)"), 150,
        im::IntConstrain(1, 5000)};
    im::Option<int, im::IntConstrain> afterBackspaceWaitMs{
        this, "AfterBackspaceWaitMs", N_("Chờ sau Backspace cuối (ms)"), 10,
        im::IntConstrain(0, 5000)};
    im::Option<int, im::IntConstrain> uinputShiftSelectDelayMs{
        this, "UinputShiftSelectDelayMs",
        N_("Delay giữa các phím uinput Shift+Left (ms)"), 1,
        im::IntConstrain(0, 1000)};
    im::HiddenOption<int, im::IntConstrain> uinputShiftSelectAckTimeoutMs{
        this, "UinputShiftSelectAckTimeoutMs",
        N_("Timeout ACK uinput Shift+Left (ms)"), 150,
        im::IntConstrain(1, 5000)};
    im::Option<int, im::IntConstrain> afterUinputShiftSelectWaitMs{
        this, "AfterUinputShiftSelectWaitMs",
        N_("Chờ sau khi thả Shift uinput (ms)"), 5, im::IntConstrain(0, 5000)};
    // Surrounding đọc lại snapshot theo nhịp cho tới khi text trước con trỏ
    // khớp từ đang gõ. Quá SurroundingCheckWaitMs thì lượt đó xoá bằng
    // Backspace có marker.
    im::HiddenOption<int, im::IntConstrain> surroundingCheckWaitMs{
        this, "SurroundingCheckWaitMs",
        N_("Chờ tối đa snapshot khớp trước khi xoá surrounding (ms)"), 50,
        im::IntConstrain(0, 5000)};
    im::HiddenOption<int, im::IntConstrain> surroundingPollMs{
        this, "SurroundingPollMs", N_("Nhịp đọc lại surrounding (ms)"), 1,
        im::IntConstrain(1, 1000)};
    // Lượt sửa đầu của mỗi ô: xoá xong chờ snapshot thấy chữ đã mất. Có ứng
    // dụng báo surrounding đúng nhưng lờ lệnh xoá.
    im::HiddenOption<int, im::IntConstrain> surroundingDeleteCheckWaitMs{
        this, "SurroundingDeleteCheckWaitMs",
        N_("Chờ tối đa snapshot xác nhận đã xoá surrounding (ms)"), 150,
        im::IntConstrain(1, 5000)};
    // Các key "XTest..." giữ tên cũ để file conf đã lưu vẫn đọc được.
    im::Option<int, im::IntConstrain> nativeBackspaceDelayMs{
        this, "XTestBackspaceDelayMs",
        N_("Delay giữa các Backspace Native (ms)"), 1,
        im::IntConstrain(0, 1000)};
    im::Option<int, im::IntConstrain> afterNativeBackspaceWaitMs{
        this, "AfterXTestBackspaceWaitMs",
        N_("Chờ sau Backspace cuối Native (ms)"), 10,
        im::IntConstrain(0, 5000)};
    im::Option<int, im::IntConstrain> postCommitDelayMs{
        this, "PostCommitDelayMs", N_("Delay sau mỗi commit (ms)"), 20,
        im::IntConstrain(0, 5000)};
    // Không đưa ra app cài đặt; vẫn đọc khi người dùng sửa tay file cấu hình.
    im::HiddenOption<int, im::IntConstrain> afterMarkerCommitWaitMs{
        this, "AfterMarkerCommitWaitMs",
        N_("Chờ sau marker trước khi xoá bằng phím (ms)"), 10,
        im::IntConstrain(0, 5000)};
    im::Option<bool> useUinputInsteadOfForwardKey{
        this, "UseUinputInsteadOfForwardKey",
        N_("Dùng uinput thay cho ForwardKey"), true};
    // Khoá giữ tên XTest cũ để file conf đã lưu vẫn đọc được.
    im::Option<bool> useNativeInsteadOfUinput{
        this, "UseXTestInsteadOfUinput",
        N_("Dùng Native (Libei) thay thế uinput"), false};
    im::Option<bool> enableMouseTracking{
        this, "EnableMouseTracking", N_("Tự reset bộ gõ sau khi click chuột"),
        true};
    // Không đưa ra app cài đặt; vẫn tắt được bằng cách sửa tay file cấu hình.
    im::HiddenOption<bool> forwardFirstCharacter{
        this, "ForwardFirstCharacter", N_("Chuyển tiếp phím đầu cho ứng dụng"),
        true};);

ARECA_CONFIGURATION(
    ArecaConfig,
    im::HiddenOption<PresentationMode> presentationMode{
        this, "PresentationMode", N_("Chế độ hiển thị"),
        PresentationMode::Rewrite};
    // Chế độ gõ trước khi Ctrl+Shift chuyển sang Redirect, để chuyển về đúng
    // nó.
    im::HiddenOption<PresentationMode> lastTypingMode{
        this, "LastTypingMode", N_("Chế độ gõ trước Redirect"),
        PresentationMode::Rewrite};
    im::HiddenOption<im::KeyList, im::ListConstrain<im::KeyConstrain>>
        switchModeKey{
            this,
            "SwitchModeKey",
            N_("Phím tắt chuyển chế độ gõ"),
            {},
            im::KeyListConstrain(im::KeyConstrainFlag::AllowModifierLess)};
    im::KeyListOption selectBackendKey{
        this,
        "SelectBackendKey",
        N_("Phím tắt chọn chế độ / backend cho ứng dụng"),
        {im::Key("grave")},
        im::KeyListConstrain(im::KeyConstrainFlag::AllowModifierLess)};
    im::HiddenOption<std::string> trayIcon{
        this, "TrayIcon", N_("Biểu tượng khay hệ thống"), "ibus-areca"};
    im::Option<bool> showTrayIcon{
        this, "ShowTrayIcon", N_("Hiện biểu tượng trên thanh hệ thống"), false};
    im::OptionWithAnnotation<std::string, StringListAnnotation>
        bambooInputMethod{this, "BambooInputMethod", N_("Kiểu gõ Bamboo"),
                          "Telex 2"};
    im::OptionWithAnnotation<std::string, StringListAnnotation> outputCharset{
        this, "OutputCharset", N_("Bảng mã đầu ra"), "Unicode"};
    im::OptionWithAnnotation<SpellcheckMode, im::EnumAnnotation> spellcheckMode{
        this, "SpellcheckMode", N_("Chế độ kiểm tra chính tả"),
        SpellcheckMode::Realtime};
    im::Option<bool> modernStyle{
        this, "ModernStyle", N_("Đặt dấu kiểu oà, uý thay cho òa, úy"), true};
    im::Option<bool> autoCapitalizeAfterPunctuation{
        this, "AutoCapitalizeAfterPunctuation",
        N_("Tự viết hoa sau dấu kết câu (. ! ?)"), false};
    im::Option<bool> emojiSuggestion{this, "EmojiSuggestion",
                                     N_("Gợi ý emoji khi gõ :từ"), false};
    im::Option<bool> ctrlShiftRedirect{
        this, "CtrlShiftRedirect",
        N_("Ctrl+Shift chuyển qua lại tiếng Việt và EN"), false};
    im::Option<bool> phraseSuggestion{this, "PhraseSuggestion",
                                      N_("Gợi ý chữ tiếp theo"), false};
    im::Option<bool> phraseLearning{this, "PhraseLearning",
                                    N_("Học cụm từ hay gõ"), false};
    im::Option<bool> phraseSuggestionEnglish{this, "PhraseSuggestionEnglish",
                                             N_("Gợi ý cả tiếng Anh"), false};
    im::Option<bool> enableMacro{this, "EnableMacro", N_("Bật macro"), true};
    im::Option<bool> capitalizeMacro{this, "CapitalizeMacro",
                                     N_("Tự đổi hoa/thường cho nội dung macro"),
                                     true};
    im::Option<bool> revertMacroOnBackspace{
        this, "RevertMacroOnBackspace", N_("Hoàn tác macro khi nhấn Backspace"),
        true};
    im::OptionWithAnnotation<MacroBypassModifier, im::EnumAnnotation>
        macroBypassModifier{this, "MacroBypassModifier",
                            N_("Phím giữ để tạm bỏ qua macro khi nhấn Space"),
                            MacroBypassModifier::Shift};
    im::Option<bool> backspaceRecovery{
        this, "BackspaceRecovery",
        N_("Khôi phục lỗi chính tả khi nhấn Backspace"), true};
    im::Option<bool> restoreSurroundingText{
        this, "RestoreSurroundingText", N_("Cho phép sửa từ đã commit"), false};
    im::Option<bool> disableVietnameseInTerminal{
        this, "DisableVietnameseInTerminal",
        N_("Tắt tiếng Việt trong terminal"), false};
    im::Option<bool> debug{this, "Debug", N_("Bật log debug Areca"), false};);

} // namespace areca
