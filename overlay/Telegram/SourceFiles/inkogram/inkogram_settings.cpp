// This file is part of Inkogram Desktop, based on AyuGram Desktop
// and Telegram Desktop. Licensed under GNU GPL v3.
//
// Разработано gDev
#include "inkogram/inkogram_settings.h"

#include "settings.h"
#include "ui/text/text_entity.h"

#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QSaveFile>
#include <QtCore/QUrl>
#include <QtCore/QUrlQuery>
#include <QtGui/QDesktopServices>

namespace Inkogram {
namespace {

struct Values {
	bool loaded = false;
	bool blurPreviews = false;
	bool cleanLinks = true;
	bool quickReplies = true;
};

Values State;

[[nodiscard]] QString SettingsPath() {
	return cWorkingDir() + u"tdata/inkogram.json"_q;
}

void Load() {
	if (State.loaded) {
		return;
	}
	State.loaded = true;
	auto file = QFile(SettingsPath());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto object = QJsonDocument::fromJson(file.readAll()).object();
	State.blurPreviews = object.value(u"blurPreviews"_q).toBool(
		State.blurPreviews);
	State.cleanLinks = object.value(u"cleanLinks"_q).toBool(
		State.cleanLinks);
	State.quickReplies = object.value(u"quickReplies"_q).toBool(
		State.quickReplies);
}

void Save() {
	auto object = QJsonObject();
	object.insert(u"blurPreviews"_q, State.blurPreviews);
	object.insert(u"cleanLinks"_q, State.cleanLinks);
	object.insert(u"quickReplies"_q, State.quickReplies);
	auto file = QSaveFile(SettingsPath());
	if (file.open(QIODevice::WriteOnly)) {
		file.write(QJsonDocument(object).toJson());
		file.commit();
	}
}

[[nodiscard]] bool IsTrackingKey(const QString &key) {
	const auto lower = key.toLower();
	if (lower.startsWith(u"utm_"_q)) {
		return true;
	}
	static const auto kKeys = QStringList{
		u"fbclid"_q,
		u"gclid"_q,
		u"dclid"_q,
		u"gbraid"_q,
		u"wbraid"_q,
		u"msclkid"_q,
		u"yclid"_q,
		u"ysclid"_q,
		u"igshid"_q,
		u"igsh"_q,
		u"mc_cid"_q,
		u"mc_eid"_q,
		u"_hsenc"_q,
		u"_hsmi"_q,
		u"mkt_tok"_q,
		u"ttclid"_q,
		u"twclid"_q,
		u"si"_q,
	};
	return kKeys.contains(lower);
}

struct Edit {
	int from = 0;
	int length = 0;
	QString replacement;
};

void ApplyEdits(TextWithTags &text, const std::vector<Edit> &edits) {
	for (auto i = edits.rbegin(); i != edits.rend(); ++i) {
		const auto delta = int(i->replacement.size()) - i->length;
		const auto end = i->from + i->length;
		text.text.replace(i->from, i->length, i->replacement);
		for (auto &tag : text.tags) {
			const auto tagEnd = tag.offset + tag.length;
			if (tag.offset >= end) {
				tag.offset += delta;
			} else if (tagEnd >= end && tag.offset <= i->from) {
				tag.length += delta;
			}
		}
	}
}

void CleanLinksIn(TextWithTags &text) {
	static const auto kUrl = QRegularExpression(
		u"https?://[^\\s<>\"]+"_q,
		QRegularExpression::CaseInsensitiveOption);
	auto edits = std::vector<Edit>();
	auto matches = kUrl.globalMatch(text.text);
	while (matches.hasNext()) {
		const auto match = matches.next();
		const auto url = match.captured(0);
		const auto cleaned = CleanUrl(url);
		if (cleaned != url) {
			edits.push_back({
				.from = int(match.capturedStart(0)),
				.length = int(match.capturedLength(0)),
				.replacement = cleaned,
			});
		}
	}
	ApplyEdits(text, edits);
}

[[nodiscard]] QString UnescapeReply(QString value) {
	value.replace(u"\\n"_q, u"\n"_q);
	return value.trimmed();
}

[[nodiscard]] QString FindQuickReply(const QString &shortcut) {
	auto file = QFile(QuickRepliesPath());
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
		return QString();
	}
	const auto lines = QString::fromUtf8(file.readAll()).split('\n');
	for (const auto &line : lines) {
		const auto trimmed = line.trimmed();
		if (!trimmed.startsWith('/')) {
			continue;
		}
		const auto separator = trimmed.indexOf('=');
		if (separator <= 1) {
			continue;
		}
		const auto key = trimmed.left(separator).trimmed();
		if (key.compare(shortcut, Qt::CaseInsensitive) == 0) {
			return UnescapeReply(trimmed.mid(separator + 1));
		}
	}
	return QString();
}

void WriteQuickRepliesExample() {
	auto file = QSaveFile(QuickRepliesPath());
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
		return;
	}
	file.write(QString(
		u"# Быстрые ответы Inkogram\n"
		"# Формат: /команда = текст ответа\n"
		"# Отправьте сообщение, состоящее только из команды,\n"
		"# и вместо неё уйдёт текст ответа.\n"
		"# Перенос строки внутри ответа: \\n\n"
		"\n"
		"/привет = Привет! Как дела?\n"
		"/спасибо = Спасибо большое!\n"
		"/позже = Сейчас не могу ответить, напишу позже.\n"
		"/адрес = Мой адрес:\\nг. ..., ул. ..., д. ...\n"_q).toUtf8());
	file.commit();
}

} // namespace

bool BlurPreviews() {
	Load();
	return State.blurPreviews;
}

void SetBlurPreviews(bool enabled) {
	Load();
	State.blurPreviews = enabled;
	Save();
}

bool CleanLinks() {
	Load();
	return State.cleanLinks;
}

void SetCleanLinks(bool enabled) {
	Load();
	State.cleanLinks = enabled;
	Save();
}

bool QuickReplies() {
	Load();
	return State.quickReplies;
}

void SetQuickReplies(bool enabled) {
	Load();
	State.quickReplies = enabled;
	Save();
}

QString QuickRepliesPath() {
	return cWorkingDir() + u"tdata/inkogram_quick_replies.txt"_q;
}

void OpenQuickRepliesFile() {
	if (!QFile::exists(QuickRepliesPath())) {
		WriteQuickRepliesExample();
	}
	QDesktopServices::openUrl(QUrl::fromLocalFile(QuickRepliesPath()));
}

QString CleanUrl(const QString &url) {
	const auto parsed = QUrl(url);
	if (!parsed.isValid() || !parsed.hasQuery()) {
		return url;
	}
	auto query = QUrlQuery(parsed);
	auto changed = false;
	for (const auto &item : query.queryItems()) {
		if (IsTrackingKey(item.first)) {
			query.removeAllQueryItems(item.first);
			changed = true;
		}
	}
	if (!changed) {
		return url;
	}
	auto result = parsed;
	if (query.isEmpty()) {
		result.setQuery(QString());
	} else {
		result.setQuery(query);
	}
	return result.toString();
}

void PrepareOutgoing(TextWithTags &text) {
	if (QuickReplies()) {
		const auto trimmed = text.text.trimmed();
		if (trimmed.startsWith('/') && !trimmed.contains(' ')) {
			const auto reply = FindQuickReply(trimmed);
			if (!reply.isEmpty()) {
				text = TextWithTags{ .text = reply, .tags = {} };
			}
		}
	}
	if (CleanLinks()) {
		CleanLinksIn(text);
	}
}

} // namespace Inkogram
