// This file is part of Inkogram Desktop, based on AyuGram Desktop
// and Telegram Desktop. Licensed under GNU GPL v3.
//
// Разработано gDev
#pragma once

#include <cstdint>

class PeerData;

namespace Window {
class SessionController;
} // namespace Window

namespace Inkogram {

void AskUnlockChat(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer,
	Fn<void()> unlocked);

void ToggleChatLock(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);

// Re-evaluates which locked chats are shown in the chats list.
void RefreshHiddenChats(uint64_t extraPeerId = 0);

// Ctrl+Shift+H: asks the password and shows hidden chats, or hides them again.
void ToggleHiddenChats(not_null<Window::SessionController*> controller);

} // namespace Inkogram
