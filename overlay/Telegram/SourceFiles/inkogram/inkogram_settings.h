// This file is part of Inkogram Desktop, based on AyuGram Desktop
// and Telegram Desktop. Licensed under GNU GPL v3.
//
// Разработано gDev
#pragma once

#include <cstdint>
#include <vector>

#include <QtCore/QString>

struct TextWithTags;

namespace Inkogram {

[[nodiscard]] bool BlurPreviews();
void SetBlurPreviews(bool enabled);

[[nodiscard]] bool CleanLinks();
void SetCleanLinks(bool enabled);

[[nodiscard]] bool QuickReplies();
void SetQuickReplies(bool enabled);

[[nodiscard]] QString QuickRepliesPath();
void OpenQuickRepliesFile();

[[nodiscard]] bool ForwardWithoutAuthor();
void SetForwardWithoutAuthor(bool enabled);

[[nodiscard]] bool IsChatSilent(uint64_t peerId);
void SetChatSilent(uint64_t peerId, bool silent);

[[nodiscard]] std::vector<uint64_t> SilentChats();

[[nodiscard]] int AutoDeleteSeconds(uint64_t peerId);
void SetAutoDeleteSeconds(uint64_t peerId, int seconds);
[[nodiscard]] std::vector<uint64_t> AutoDeleteChats();

struct ReadLaterItem {
	uint64_t peerId = 0;
	int64_t msgId = 0;
	QString text;
};
[[nodiscard]] std::vector<ReadLaterItem> ReadLaterItems();
[[nodiscard]] bool IsReadLater(uint64_t peerId, int64_t msgId);
void AddReadLater(const ReadLaterItem &item);
void RemoveReadLater(uint64_t peerId, int64_t msgId);
void ClearReadLater();

[[nodiscard]] int AutoLockMinutes();
void SetAutoLockMinutes(int minutes);
[[nodiscard]] bool HasUnlockedState();

[[nodiscard]] int CacheClearDays();
void SetCacheClearDays(int days);
[[nodiscard]] qint64 LastCacheClear();
void MarkCacheCleared();

// Backup of all Inkogram settings to a single JSON file.
[[nodiscard]] bool ExportSettings(const QString &path);
[[nodiscard]] bool ImportSettings(const QString &path);

[[nodiscard]] bool CheckUpdates();
void SetCheckUpdates(bool enabled);
// Smooth mouse-wheel scrolling.
[[nodiscard]] bool SmoothScroll();
void SetSmoothScroll(bool enabled);
// Interface animations: 0 - normal, 1 - smooth (slower), 2 - off.
[[nodiscard]] int AnimationMode();
void SetAnimationMode(int mode);

[[nodiscard]] bool FocusManual();
void SetFocusManual(bool value);
[[nodiscard]] bool FocusAuto();
void SetFocusAuto(bool value);
[[nodiscard]] bool FocusSound();
void SetFocusSound(bool value);
[[nodiscard]] bool FocusDesktop();
void SetFocusDesktop(bool value);
[[nodiscard]] bool FocusActive();
void SetFocusActive(bool value);
[[nodiscard]] bool FocusSavedSound();
void SetFocusSavedSound(bool value);
[[nodiscard]] bool FocusSavedDesktop();
void SetFocusSavedDesktop(bool value);
[[nodiscard]] bool WizardDone();
void SetWizardDone(bool value);
[[nodiscard]] int FocusFrom();
void SetFocusFrom(int value);
[[nodiscard]] int FocusTo();
void SetFocusTo(int value);
[[nodiscard]] int OptProfile();
void SetOptProfile(int value);
[[nodiscard]] int ThemeIndex();
void SetThemeIndex(int value);

// Local pins: unlimited, stored only on this device. Order 1 = topmost.
[[nodiscard]] int LocalPinOrder(uint64_t peerId);
[[nodiscard]] std::vector<uint64_t> LocalPins();
bool ToggleLocalPinId(uint64_t peerId); // Returns true if now pinned.

[[nodiscard]] bool Glass();
void SetGlass(bool enabled);
[[nodiscard]] int GlassDensity(); // 0..100
void SetGlassDensity(int value);
[[nodiscard]] int GlassGlare(); // 0..100
void SetGlassGlare(int value);
[[nodiscard]] qint64 LastUpdateCheck();
void MarkUpdateChecked();
[[nodiscard]] QString NotifiedVersion();
void SetNotifiedVersion(const QString &version);
// True when `candidate` (like "v1.4.0" or "1.4") is newer than `current`.
[[nodiscard]] bool IsNewerVersion(
	const QString &candidate,
	const QString &current);

[[nodiscard]] QString ExpandVariables(const QString &text);
[[nodiscard]] QString CleanUrl(const QString &url);
void PrepareOutgoing(TextWithTags &text);

[[nodiscard]] bool HasChatPassword();
[[nodiscard]] bool CheckChatPassword(const QString &password);
void SetChatPassword(const QString &password);

[[nodiscard]] bool IsChatLocked(uint64_t peerId);
[[nodiscard]] bool ChatNeedsUnlock(uint64_t peerId);
void LockChat(uint64_t peerId);
void RemoveChatLock(uint64_t peerId);
void MarkChatUnlocked(uint64_t peerId);
void RelockAll();

[[nodiscard]] bool HideLocked();
void SetHideLocked(bool enabled);
[[nodiscard]] bool HiddenRevealed();
void SetHiddenRevealed(bool revealed);
// Locked chat that must not be shown in the chats list right now.
[[nodiscard]] bool IsChatConcealed(uint64_t peerId);
[[nodiscard]] std::vector<uint64_t> LockedChats();

} // namespace Inkogram
