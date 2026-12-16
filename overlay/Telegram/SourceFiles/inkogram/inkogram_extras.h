// This file is part of Inkogram Desktop, based on AyuGram Desktop
// and Telegram Desktop. Licensed under GNU GPL v3.
//
// Разработано gDev
#pragma once

#include <cstdint>

#include "data/data_types.h"

#include <QtCore/QString>

class HistoryItem;
class PeerData;

namespace Ui {
class PopupMenu;
} // namespace Ui

namespace Dialogs {
class Entry;
} // namespace Dialogs

namespace Window {
class SessionController;
} // namespace Window

namespace Inkogram {

// "Pin locally" / "Unpin locally" label for a chat context menu.
[[nodiscard]] QString LocalPinLabel(not_null<Dialogs::Entry*> entry);

// Toggles an unlimited, device-only pin of a chat.
void ToggleLocalPin(
	not_null<Window::SessionController*> controller,
	not_null<Dialogs::Entry*> entry);

// Starts the background timer that deletes old own messages in chats
// with auto-delete enabled. Safe to call more than once.
void StartBackgroundTasks();

// Label of the auto-delete action for a chat, like "Автоудаление: 1 день".
[[nodiscard]] QString AutoDeleteLabel(uint64_t peerId);

// Switches the chat to the next auto-delete period (off, 1 hour, 1 day,
// 1 week, off).
void CycleAutoDelete(uint64_t peerId);

// "Read later" entry in a message context menu.
void AddReadLaterAction(
	not_null<Ui::PopupMenu*> menu,
	HistoryItem *item,
	not_null<Window::SessionController*> controller);

// True when at least one of the messages belongs to a password-protected
// chat, so forwarding them deserves a confirmation.
[[nodiscard]] bool ForwardNeedsWarning(const MessageIdsList &ids);

// Asks GitHub for the latest Inkogram release. When `manual` is true the
// result is always shown, otherwise only a newer version is announced.
void CheckForUpdates(bool manual);

// Box with the "read later" list.
void ShowReadLater(not_null<Window::SessionController*> controller);

// "Настройки Inkogram": overview of per-chat settings, timers, backup.
void ShowSettingsHub(not_null<Window::SessionController*> controller);

} // namespace Inkogram
