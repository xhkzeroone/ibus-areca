#pragma once

#include <future>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "im/im.h"

#include "adaptive_wait.h"
#include "areca_config.h"
#include "bamboo_engine_adapter.h"
#include "ctrl_shift_chord.h"
#include "emoji_dictionary.h"
#include "engine_host.h"
#include "event_loop_post.h"
#include "forward_backspace_backend.h"
#include "input_scheduler.h"
#include "input_type_detector.h"
#include "native_backspace_backend.h"
#include "native_device.h"
#include "native_shift_select_backend.h"
#include "notification/input_method_announcement.h"
#include "phrase_suggestion.h"
#include "preedit_mode.h"
#include "redirect_mode.h"
#include "rewrite_mode.h"
#include "surrounding_reliability.h"
#include "surrounding_text_backend.h"
#include "uinput_backspace_backend.h"
#include "uinput_device.h"
#include "uinput_shift_select_backend.h"
#include "unmarked_rewrite_backend.h"

namespace areca {

struct ReliabilityDecision {
  bool browserAutocomplete = false;
  bool useSurrounding = false;
};

class WindowFocusTracker;
class MouseClickTracker;

// Lõi bộ gõ dùng chung cho mọi input context trong process. Engine
// IBus của từng ô nhập chuyển sự kiện vào đây.
// Mỗi trường là timing của SchedulerTiming; -1 là chưa ghi đè.
struct AppTimingOverrides {
  int32_t backspaceDelayMs = -1;
  int32_t afterBackspaceWaitMs = -1;
  int32_t uinputShiftSelectDelayMs = -1;
  int32_t afterUinputShiftSelectWaitMs = -1;
  int32_t nativeBackspaceDelayMs = -1;
  int32_t afterNativeBackspaceWaitMs = -1;
  int32_t postCommitDelayMs = -1;
};

class ArecaEngine final {
public:
  // `emojiLoader` đọc dữ liệu emoji cho gợi ý ":từ"; rỗng thì không gợi ý.
  explicit ArecaEngine(EngineHost &host,
                       EmojiAnnotationLoader emojiLoader = {});
  ~ArecaEngine();
  ArecaEngine(const ArecaEngine &) = delete;
  ArecaEngine &operator=(const ArecaEngine &) = delete;

  void keyEvent(im::KeyEvent &event);
  std::string subMode(im::InputContext &inputContext);
  std::string overrideIcon();
  // Ô đang gõ ở chế độ Redirect; không có ô nào thì theo chế độ chung.
  bool redirectActive(im::InputContext *inputContext);
  bool trayIconEnabled() const { return config_.showTrayIcon.value(); }
  bool debugLoggingEnabled() const { return config_.debug.value(); }
  std::string subModeLabel(im::InputContext &inputContext);
  void activate(im::InputContext &activated);
  void deactivate(im::InputContext &deactivated);
  void reset(im::InputContext &resetContext);
  // Client vừa gửi surrounding text mới.
  void surroundingTextUpdated(im::InputContext &inputContext);
  // Người dùng vừa chuyển sang bộ gõ Areca.
  void announceSwitchedIn();
  im::UserInterfaceManager &userInterfaceManager() {
    return userInterfaceManager_;
  }

  const im::Configuration *getConfig() const;
  const im::Configuration *getSubConfig(const std::string &path) const;
  void setConfig(const im::RawConfig &config);
  void setSubConfig(const std::string &path, const im::RawConfig &config);
  void reloadConfig();
  void save();
  std::string configPath(const char *relativePath) const;

private:
  InputModeHandler &handlerFor(im::InputContext &inputContext);
  PresentationMode effectivePresentationMode(im::InputContext &inputContext);
  static const char *presentationModeName(PresentationMode mode);
  void switchPresentationMode(im::InputContext &inputContext);
  // Chuyển qua lại giữa chế độ gõ đang dùng và Redirect.
  void toggleRedirectMode(im::InputContext &inputContext);
  void setPresentationMode(im::InputContext &inputContext,
                           PresentationMode next);
  SchedulerTiming timing(im::InputContext &inputContext);
  SchedulerTiming baseTiming() const;
  bool debugEnabled() const { return config_.debug.value(); }
  RewriteBackendSelection selectRewriteBackend(im::InputContext &inputContext,
                                               const BambooResult &result);
  RewriteBackend *resolvePreferredSurroundingBackend();
  void handleSurroundingDeleteChecked(im::InputContext &inputContext,
                                      bool confirmed);
  RewriteBackend *resolvePreferredShiftSelectBackend();
  RewriteBackend *resolvePreferredBackspaceBackend(bool preferHardware = false);
  RewriteBackend *resolveUnmarkedBackspaceBackend(bool preferHardware);
  std::string describeAutoBackend(const std::string &appName);
  std::string describeShiftSelectBackend();
  std::string describeBackspaceBackend(bool preferHardware = false);
  ReliabilityDecision evaluateReliability(im::InputContext &inputContext,
                                          const std::string &shownText,
                                          const std::string &program);
  std::string resolveProgram(im::InputContext &inputContext,
                             RewriteInputState *state);
  void protectBackendVerdict(im::InputContext &inputContext,
                             const char *reason);
  void clearBackendVerdictForLifecycle(im::InputContext &inputContext,
                                       const char *eventName);
  bool backendVerdictProtected(im::InputContext &inputContext) const;
  // Rewrite chỉ restore từ surrounding khi app đang dùng backend surrounding:
  // app phải xoá bằng phím thì snapshot của nó cũng không đáng tin.
  bool surroundingBackendInUse(im::InputContext &inputContext);
  void noteRewriteBackendChoice(im::InputContext &inputContext,
                                const RewriteBackend *backend);
  bool backspaceRecoveryEnabled() const;
  bool eraseFinalizedPreeditWord(
      im::InputContext &inputContext, uint32_t backspaceCount,
      const PreeditModeHandler::FinalizedWordEraseDone &onDone);
  void notifyUinputUnavailable();
  void scheduleDeviceWarmup();
  void applyConfig();
  void readConfigFile(im::Configuration &config, const char *relativePath);
  void saveConfigFile(const im::Configuration &config,
                      const char *relativePath) const;
  std::vector<MacroDefinition> macroDefinitions() const;

  void showBackendSelectionMenu(im::InputContext &inputContext);
  void selectBackendForApp(im::InputContext &inputContext, std::string appName,
                           AppBackendMode mode);
  bool isBackendSelecting(im::InputContext &inputContext) const;
  bool handleBackendSelectionKey(im::InputContext &inputContext,
                                 im::KeyEvent &event);

  // Gợi ý emoji khi gõ ":từ" ở chế độ Rewrite.
  void refreshEmojiSuggestions(im::InputContext &inputContext);
  bool isEmojiSuggesting(im::InputContext &inputContext) const;
  void hideEmojiSuggestions(im::InputContext &inputContext);
  bool handleEmojiSuggestionKey(im::InputContext &inputContext,
                                im::KeyEvent &event);
  void selectEmoji(im::InputContext &inputContext, std::string emoji);

  // Gợi ý phần còn lại của cụm từ sau khi gõ xong một chữ ở chế độ Rewrite.
  // Tắt option thì không hàm nào chạy tới từ điển hay đổi panel.
  void refreshPhraseSuggestions(im::InputContext &inputContext);
  bool isPhraseSuggesting(im::InputContext &inputContext) const;
  // Ô mật khẩu, ô bí mật hay terminal: tắt gợi ý và học cụm từ.
  bool phraseSuggestionBlocked(im::InputContext &inputContext);
  void hidePhraseSuggestions(im::InputContext &inputContext);
  bool handlePhraseSuggestionKey(im::InputContext &inputContext,
                                 im::KeyEvent &event);
  // Danh sách đang hiện thì giữ Space rồi bấm 1..5 để chọn; nhả Space mà không
  // bấm số mới gõ ra dấu cách.
  bool handlePhraseSpaceChord(im::InputContext &inputContext,
                              im::KeyEvent &event);
  void releasePhraseSpace(im::InputContext &inputContext);
  const PhraseMatch *phraseCandidate(im::InputContext &inputContext,
                                     int index) const;
  // `fromDoubleSpace`: chọn bằng hai lần Space, bỏ bớt dấu cách thừa.
  void selectPhrase(im::InputContext &inputContext, PhraseMatch match,
                    bool fromDoubleSpace = false);
  // Từ điển đọc xong chưa; lần gọi đầu bắt đầu đọc trên thread riêng.
  bool phraseDictionaryReady();
  // Từ điển tiếng Anh nạp riêng, chỉ khi bật gợi ý tiếng Anh.
  bool englishPhrasesReady();
  // Ghi nhớ cụm người dùng vừa gõ xong khi bật option học cụm từ.
  void learnPhrase(im::InputContext &inputContext);
  void saveLearnedPhrases(bool wait);

  void initActions();
  void updateUI(im::InputContext *ic);
  void updateInputMethodAction(im::InputContext *ic);
  void updateCharsetAction(im::InputContext *ic);
  void updatePresentationModeAction(im::InputContext *ic);
  void updateSpellcheckAction(im::InputContext *ic);
  void updateModernStyleAction(im::InputContext *ic);
  void updateMacroAction(im::InputContext *ic);
  void updateAutoCapitalizeAction(im::InputContext *ic);

  EngineHost &host_;
  im::UserInterfaceManager userInterfaceManager_;
  ArecaConfig config_;
  AdvancedConfig advancedConfig_;
  MacroTableConfig macroTable_;
  AppProfilesConfig appProfiles_;
  uint64_t macroRevision_ = 1;
  uint64_t nextPreeditRecoveryTransactionId_ = 1;
  std::unordered_map<std::string, AppBackendMode> appBackendOverridesMap_;
  // Timing riêng của từng app. Trường nào chưa đặt thì lấy ở cài đặt nâng cao.
  std::unordered_map<std::string, AppTimingOverrides> appTimingOverridesMap_;
  std::unordered_map<std::string, AppBackendMode> lastAutoBackendByApp_;
  // Backend rewrite gần nhất của mỗi app có phải surrounding không. Không xoá ở
  // reset để restore sau click vẫn biết app có dùng surrounding.
  std::unordered_map<std::string, bool> surroundingBackendByApp_;
  void rebuildAppBackendOverridesMap();
  PresentationMode activePresentationMode_ = PresentationMode::Rewrite;
  im::FactoryFor<RewriteInputState> rewriteStateFactory_;
  im::FactoryFor<PreeditInputState> preeditStateFactory_;
  bool backendVerdictContextKnown_ = false;
  im::ICUUID backendVerdictContextId_{};
  SurroundingReliabilityState backendVerdict_;
  uint64_t backendVerdictProtectedUntil_ = 0;
  // Một trạng thái adaptive dùng chung để khi đổi giữa forward và uinput,
  // thông tin máy đang chậm không bị mất.
  AdaptiveWait adaptiveWait_;
  SurroundingTextBackend surroundingBackend_;
  ForwardBackspaceBackend forwardBackspaceBackend_;
  UinputDevice uinputDevice_;
  UinputBackspaceBackend uinputBackspaceBackend_;
  UinputShiftSelectBackend uinputShiftSelectBackend_;
  NativeDevice nativeDevice_;
  NativeBackspaceBackend nativeBackspaceBackend_;
  NativeShiftSelectBackend nativeShiftSelectBackend_;
  // Cùng backend Backspace nhưng không marker, cho mục "Backspace unmarked".
  // Bọc đúng instance gốc để Backspace uinput quay lại vẫn khớp transaction.
  UnmarkedRewriteBackend unmarkedForwardBackspaceBackend_;
  UnmarkedRewriteBackend unmarkedUinputBackspaceBackend_;
  UnmarkedRewriteBackend unmarkedNativeBackspaceBackend_;
  std::unique_ptr<im::EventSourceTime> deviceWarmupTimer_;
  EventLoopPostTask backendSelectionPost_;
  EventLoopPostTask emojiSelectionPost_;
  EventLoopPostTask phraseSelectionPost_;
  struct LoadedPhrases {
    std::unique_ptr<PhraseDictionary> corpus;
    std::unique_ptr<PhraseDictionary> learned;
  };
  std::unique_ptr<PhraseDictionary> phraseDictionary_;
  std::unique_ptr<PhraseDictionary> learnedPhrases_;
  std::future<LoadedPhrases> phraseDictionaryLoad_;
  struct LoadedEnglish {
    std::unique_ptr<PhraseDictionary> phrases;
    std::unique_ptr<TelexEnglishTable> telex;
  };
  std::unique_ptr<PhraseDictionary> englishPhrases_;
  std::unique_ptr<TelexEnglishTable> telexEnglish_;
  std::future<LoadedEnglish> englishPhrasesLoad_;
  bool learnedPhrasesDirty_ = false;
  // Lúc bấm Space gõ xong chữ gần nhất, 0 nếu phím sau đó không phải Space.
  uint64_t lastPhraseSpaceUsec_ = 0;
  // Gợi ý đầu đang hiện lúc bấm Space trước đó; Space đó gõ xong chữ nên hàng
  // gợi ý đã đổi sang chữ kế tiếp khi bấm Space lần hai.
  std::optional<PhraseMatch> lastPhraseSpaceMatch_;
  // Space đang giữ khi danh sách gợi ý hiện, chưa gõ ra.
  bool phraseSpaceHeld_ = false;
  // Enter vừa gõ: không hiện lại gợi ý tới phím kế tiếp, kể cả khi chữ đang gõ
  // được commit sau Enter.
  bool phraseDismissedByEnter_ = false;
  CtrlShiftChord ctrlShiftChord_;
  bool phraseSpaceChordUsed_ = false;
  bool replayingPhraseSpace_ = false;
  im::Key phraseSpaceKey_;
  int phraseSpaceTime_ = 0;
  uint64_t phraseSpacePressUsec_ = 0;
  std::unique_ptr<im::EventSourceTime> learnedPhrasesSaveTimer_;
  std::future<void> learnedPhrasesSave_;
  EmojiDictionary emojiDictionary_;
  InputScheduler scheduler_;
  RewriteModeHandler rewriteHandler_;
  PreeditModeHandler preeditHandler_;
  RedirectModeHandler redirectHandler_;
  std::unique_ptr<WindowFocusTracker> focusTracker_;
  InputTypeDetector inputTypeDetector_;
  std::unique_ptr<MouseClickTracker> mouseTracker_;
  std::unique_ptr<InputMethodAnnouncement> inputMethodAnnouncement_;

  std::unique_ptr<im::SimpleAction> inputMethodAction_;
  std::vector<std::unique_ptr<im::SimpleAction>> inputMethodSubActions_;
  std::vector<std::string> inputMethodNames_;
  std::unique_ptr<im::Menu> inputMethodMenu_;

  std::unique_ptr<im::SimpleAction> charsetAction_;
  std::vector<std::unique_ptr<im::SimpleAction>> charsetSubActions_;
  std::vector<std::string> charsetNames_;
  std::unique_ptr<im::Menu> charsetMenu_;

  std::unique_ptr<im::SimpleAction> presentationModeAction_;
  std::vector<std::unique_ptr<im::SimpleAction>> presentationModeSubActions_;
  std::unique_ptr<im::Menu> presentationModeMenu_;

  std::unique_ptr<im::SimpleAction> spellcheckAction_;
  std::vector<std::unique_ptr<im::SimpleAction>> spellcheckSubActions_;
  std::unique_ptr<im::Menu> spellcheckMenu_;

  std::unique_ptr<im::SimpleAction> modernStyleAction_;
  std::unique_ptr<im::SimpleAction> macroAction_;
  std::unique_ptr<im::SimpleAction> autoCapitalizeAction_;
  std::unique_ptr<im::SimpleAction> settingsAction_;

  std::vector<im::ScopedConnection> actionConnections_;
};

} // namespace areca
