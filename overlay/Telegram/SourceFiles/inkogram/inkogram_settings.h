// This file is part of Inkogram Desktop, based on AyuGram Desktop
// and Telegram Desktop. Licensed under GNU GPL v3.
//
// Разработано gDev
#pragma once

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

[[nodiscard]] QString CleanUrl(const QString &url);
void PrepareOutgoing(TextWithTags &text);

} // namespace Inkogram
