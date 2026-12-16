// This file is part of Inkogram Desktop, based on AyuGram Desktop
// and Telegram Desktop. Licensed under GNU GPL v3.
//
// Разработано gDev
#include "inkogram/inkogram_settings.h"

#include "settings.h"
#include "ui/text/text_entity.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QDateTime>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtNetwork/QPasswordDigestor>
#include <QtCore/QRandomGenerator>
#include <QtCore/QRegularExpression>
#include <QtCore/QSaveFile>
#include <QtCore/QUrl>
#include <QtCore/QUrlQuery>
#include <QtGui/QDesktopServices>

#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <vector>

namespace Inkogram {
namespace {

struct Values {
	bool loaded = false;
	bool blurPreviews = false;
	bool cleanLinks = true;
	bool quickReplies = true;
	bool hideLocked = true;
	bool forwardNoAuthor = false;
	bool checkUpdates = true;
	bool smoothScroll = true;
	int animationMode = 0;
	bool focusManual = false;
	bool focusAuto = false;
	bool focusSound = true;
	bool focusDesktop = true;
	bool focusActive = false;
	bool focusSavedSound = true;
	bool focusSavedDesktop = true;
	bool wizardDone = false;
	int focusFrom = 23;
	int focusTo = 8;
	int optProfile = 0;
	int themeIndex = 0;
	std::vector<quint64> localPins;
	bool glass = false;
	int glassDensity = 60;
	int glassGlare = 30;
	qint64 lastUpdateCheck = 0;
	QString notifiedVersion;
	int autoLockMinutes = 0;
	int cacheClearDays = 0;
	qint64 lastCacheClear = 0;
	std::set<uint64_t> silentChats;
	std::map<uint64_t, int> autoDelete;
	std::vector<ReadLaterItem> readLater;
	bool hiddenRevealed = false;
	std::set<uint64_t> lockedChats;
	std::set<uint64_t> unlockedChats;
	QByteArray passwordSalt;
	QByteArray passwordHash;
};

constexpr auto kPasswordRounds = 100000;
constexpr auto kPasswordKeySize = 32;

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
	State.hideLocked = object.value(u"hideLocked"_q).toBool(
		State.hideLocked);
	State.forwardNoAuthor = object.value(u"forwardNoAuthor"_q).toBool(
		State.forwardNoAuthor);
	State.checkUpdates = object.value(u"checkUpdates"_q).toBool(
		State.checkUpdates);
	State.smoothScroll = object.value(u"smoothScroll"_q).toBool(
		State.smoothScroll);
	State.animationMode = std::clamp(
		object.value(u"animationMode"_q).toInt(State.animationMode),
		0,
		2);
	State.focusManual = object.value(u"focusManual"_q).toBool(State.focusManual);
	State.focusAuto = object.value(u"focusAuto"_q).toBool(State.focusAuto);
	State.focusSound = object.value(u"focusSound"_q).toBool(State.focusSound);
	State.focusDesktop = object.value(u"focusDesktop"_q).toBool(State.focusDesktop);
	State.focusActive = object.value(u"focusActive"_q).toBool(State.focusActive);
	State.focusSavedSound = object.value(u"focusSavedSound"_q).toBool(State.focusSavedSound);
	State.focusSavedDesktop = object.value(u"focusSavedDesktop"_q).toBool(State.focusSavedDesktop);
	State.wizardDone = object.value(u"wizardDone"_q).toBool(State.wizardDone);
	State.focusFrom = std::clamp(object.value(u"focusFrom"_q).toInt(State.focusFrom), 0, 23);
	State.focusTo = std::clamp(object.value(u"focusTo"_q).toInt(State.focusTo), 0, 23);
	State.optProfile = std::clamp(object.value(u"optProfile"_q).toInt(State.optProfile), 0, 3);
	State.themeIndex = std::clamp(object.value(u"themeIndex"_q).toInt(State.themeIndex), 0, 4);
	State.localPins.clear();
	for (const auto &value : object.value(u"localPins"_q).toArray()) {
		auto ok = false;
		const auto id = value.toString().toULongLong(&ok);
		if (ok && id) {
			State.localPins.push_back(id);
		}
	}
	State.glass = object.value(u"glass"_q).toBool(State.glass);
	State.glassDensity = std::clamp(
		object.value(u"glassDensity"_q).toInt(State.glassDensity),
		0,
		100);
	State.glassGlare = std::clamp(
		object.value(u"glassGlare"_q).toInt(State.glassGlare),
		0,
		100);
	State.lastUpdateCheck = object.value(u"lastUpdateCheck"_q).toString(
		).toLongLong();
	State.notifiedVersion = object.value(u"notifiedVersion"_q).toString();
	State.autoLockMinutes = std::max(
		object.value(u"autoLockMinutes"_q).toInt(), 0);
	State.cacheClearDays = std::max(
		object.value(u"cacheClearDays"_q).toInt(), 0);
	State.lastCacheClear = object.value(u"lastCacheClear"_q).toString(
		).toLongLong();
	for (const auto &value : object.value(u"silentChats"_q).toArray()) {
		State.silentChats.insert(value.toString().toULongLong());
	}
	const auto autoDelete = object.value(u"autoDelete"_q).toObject();
	for (auto i = autoDelete.begin(); i != autoDelete.end(); ++i) {
		const auto seconds = i.value().toInt();
		if (seconds > 0) {
			State.autoDelete[i.key().toULongLong()] = seconds;
		}
	}
	for (const auto &value : object.value(u"readLater"_q).toArray()) {
		const auto entry = value.toObject();
		State.readLater.push_back({
			.peerId = entry.value(u"peer"_q).toString().toULongLong(),
			.msgId = entry.value(u"msg"_q).toString().toLongLong(),
			.text = entry.value(u"text"_q).toString(),
		});
	}
	State.passwordSalt = QByteArray::fromBase64(
		object.value(u"passwordSalt"_q).toString().toLatin1());
	State.passwordHash = QByteArray::fromBase64(
		object.value(u"passwordHash"_q).toString().toLatin1());
	for (const auto &value : object.value(u"lockedChats"_q).toArray()) {
		State.lockedChats.insert(value.toString().toULongLong());
	}
}

void Save() {
	auto object = QJsonObject();
	object.insert(u"blurPreviews"_q, State.blurPreviews);
	object.insert(u"cleanLinks"_q, State.cleanLinks);
	object.insert(u"quickReplies"_q, State.quickReplies);
	object.insert(u"hideLocked"_q, State.hideLocked);
	object.insert(u"forwardNoAuthor"_q, State.forwardNoAuthor);
	object.insert(u"autoLockMinutes"_q, State.autoLockMinutes);
	object.insert(u"checkUpdates"_q, State.checkUpdates);
	object.insert(u"smoothScroll"_q, State.smoothScroll);
	object.insert(u"animationMode"_q, State.animationMode);
	object.insert(u"focusManual"_q, State.focusManual);
	object.insert(u"focusAuto"_q, State.focusAuto);
	object.insert(u"focusSound"_q, State.focusSound);
	object.insert(u"focusDesktop"_q, State.focusDesktop);
	object.insert(u"focusActive"_q, State.focusActive);
	object.insert(u"focusSavedSound"_q, State.focusSavedSound);
	object.insert(u"focusSavedDesktop"_q, State.focusSavedDesktop);
	object.insert(u"wizardDone"_q, State.wizardDone);
	object.insert(u"focusFrom"_q, State.focusFrom);
	object.insert(u"focusTo"_q, State.focusTo);
	object.insert(u"optProfile"_q, State.optProfile);
	object.insert(u"themeIndex"_q, State.themeIndex);
	auto pins = QJsonArray();
	for (const auto id : State.localPins) {
		pins.append(QString::number(id));
	}
	object.insert(u"localPins"_q, pins);
	object.insert(u"glass"_q, State.glass);
	object.insert(u"glassDensity"_q, State.glassDensity);
	object.insert(u"glassGlare"_q, State.glassGlare);
	object.insert(
		u"lastUpdateCheck"_q,
		QString::number(State.lastUpdateCheck));
	object.insert(u"notifiedVersion"_q, State.notifiedVersion);
	object.insert(u"cacheClearDays"_q, State.cacheClearDays);
	object.insert(
		u"lastCacheClear"_q,
		QString::number(State.lastCacheClear));
	auto silent = QJsonArray();
	for (const auto id : State.silentChats) {
		silent.append(QString::number(id));
	}
	object.insert(u"silentChats"_q, silent);
	auto autoDelete = QJsonObject();
	for (const auto &[id, seconds] : State.autoDelete) {
		autoDelete.insert(QString::number(id), seconds);
	}
	object.insert(u"autoDelete"_q, autoDelete);
	auto later = QJsonArray();
	for (const auto &item : State.readLater) {
		auto entry = QJsonObject();
		entry.insert(u"peer"_q, QString::number(item.peerId));
		entry.insert(u"msg"_q, QString::number(item.msgId));
		entry.insert(u"text"_q, item.text);
		later.append(entry);
	}
	object.insert(u"readLater"_q, later);
	object.insert(
		u"passwordSalt"_q,
		QString::fromLatin1(State.passwordSalt.toBase64()));
	object.insert(
		u"passwordHash"_q,
		QString::fromLatin1(State.passwordHash.toBase64()));
	auto locked = QJsonArray();
	for (const auto id : State.lockedChats) {
		locked.append(QString::number(id));
	}
	object.insert(u"lockedChats"_q, locked);
	auto file = QSaveFile(SettingsPath());
	if (file.open(QIODevice::WriteOnly)) {
		file.write(QJsonDocument(object).toJson());
		file.commit();
	}
}

[[nodiscard]] QByteArray HashPassword(
		const QString &password,
		const QByteArray &salt) {
	return QPasswordDigestor::deriveKeyPbkdf2(
		QCryptographicHash::Sha256,
		password.toUtf8(),
		salt,
		kPasswordRounds,
		kPasswordKeySize);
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
		"# Переменные: {дата}, {время}, {день}\n"
		"\n"
		"/привет = Привет! Как дела?\n"
		"/спасибо = Спасибо большое!\n"
		"/позже = Сейчас не могу ответить, напишу позже.\n"
		"/адрес = Мой адрес:\\nг. ..., ул. ..., д. ...\n"
		"/встреча = Давайте встретимся сегодня, {дата}, в {время}.\n"_q).toUtf8());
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

bool HasChatPassword() {
	Load();
	return !State.passwordHash.isEmpty();
}

bool CheckChatPassword(const QString &password) {
	Load();
	if (State.passwordHash.isEmpty()) {
		return false;
	}
	return HashPassword(password, State.passwordSalt) == State.passwordHash;
}

void SetChatPassword(const QString &password) {
	Load();
	State.passwordSalt = QByteArray(16, 0);
	for (auto &byte : State.passwordSalt) {
		byte = char(QRandomGenerator::system()->generate() & 0xFF);
	}
	State.passwordHash = HashPassword(password, State.passwordSalt);
	Save();
}

bool IsChatLocked(uint64_t peerId) {
	Load();
	return State.lockedChats.contains(peerId);
}

bool ChatNeedsUnlock(uint64_t peerId) {
	Load();
	return State.lockedChats.contains(peerId)
		&& !State.unlockedChats.contains(peerId);
}

void LockChat(uint64_t peerId) {
	Load();
	State.lockedChats.insert(peerId);
	State.unlockedChats.erase(peerId);
	Save();
}

void RemoveChatLock(uint64_t peerId) {
	Load();
	State.lockedChats.erase(peerId);
	State.unlockedChats.erase(peerId);
	if (State.lockedChats.empty()) {
		State.passwordSalt.clear();
		State.passwordHash.clear();
	}
	Save();
}

void MarkChatUnlocked(uint64_t peerId) {
	Load();
	State.unlockedChats.insert(peerId);
}

void RelockAll() {
	Load();
	State.unlockedChats.clear();
	State.hiddenRevealed = false;
}

bool HideLocked() {
	Load();
	return State.hideLocked;
}

void SetHideLocked(bool enabled) {
	Load();
	State.hideLocked = enabled;
	Save();
}

bool HiddenRevealed() {
	Load();
	return State.hiddenRevealed;
}

void SetHiddenRevealed(bool revealed) {
	Load();
	State.hiddenRevealed = revealed;
}

bool IsChatConcealed(uint64_t peerId) {
	Load();
	return State.hideLocked
		&& !State.hiddenRevealed
		&& State.lockedChats.contains(peerId);
}

std::vector<uint64_t> LockedChats() {
	Load();
	return std::vector<uint64_t>(
		State.lockedChats.begin(),
		State.lockedChats.end());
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

bool ForwardWithoutAuthor() {
	Load();
	return State.forwardNoAuthor;
}

void SetForwardWithoutAuthor(bool enabled) {
	Load();
	State.forwardNoAuthor = enabled;
	Save();
}

bool IsChatSilent(uint64_t peerId) {
	Load();
	return State.silentChats.contains(peerId);
}

void SetChatSilent(uint64_t peerId, bool silent) {
	Load();
	if (silent) {
		State.silentChats.insert(peerId);
	} else {
		State.silentChats.erase(peerId);
	}
	Save();
}

bool CheckUpdates() {
	Load();
	return State.checkUpdates;
}

void SetCheckUpdates(bool enabled) {
	Load();
	State.checkUpdates = enabled;
	Save();
}

bool SmoothScroll() {
	Load();
	return State.smoothScroll;
}

void SetSmoothScroll(bool enabled) {
	Load();
	State.smoothScroll = enabled;
	Save();
}

int AnimationMode() {
	Load();
	return State.animationMode;
}

void SetAnimationMode(int mode) {
	Load();
	State.animationMode = std::clamp(mode, 0, 2);
	Save();
}

bool FocusManual() {
	Load();
	return State.focusManual;
}

void SetFocusManual(bool value) {
	Load();
	State.focusManual = value;
	Save();
}

bool FocusAuto() {
	Load();
	return State.focusAuto;
}

void SetFocusAuto(bool value) {
	Load();
	State.focusAuto = value;
	Save();
}

bool FocusSound() {
	Load();
	return State.focusSound;
}

void SetFocusSound(bool value) {
	Load();
	State.focusSound = value;
	Save();
}

bool FocusDesktop() {
	Load();
	return State.focusDesktop;
}

void SetFocusDesktop(bool value) {
	Load();
	State.focusDesktop = value;
	Save();
}

bool FocusActive() {
	Load();
	return State.focusActive;
}

void SetFocusActive(bool value) {
	Load();
	State.focusActive = value;
	Save();
}

bool FocusSavedSound() {
	Load();
	return State.focusSavedSound;
}

void SetFocusSavedSound(bool value) {
	Load();
	State.focusSavedSound = value;
	Save();
}

bool FocusSavedDesktop() {
	Load();
	return State.focusSavedDesktop;
}

void SetFocusSavedDesktop(bool value) {
	Load();
	State.focusSavedDesktop = value;
	Save();
}

bool WizardDone() {
	Load();
	return State.wizardDone;
}

void SetWizardDone(bool value) {
	Load();
	State.wizardDone = value;
	Save();
}

int FocusFrom() {
	Load();
	return State.focusFrom;
}

void SetFocusFrom(int value) {
	Load();
	State.focusFrom = std::clamp(value, 0, 23);
	Save();
}

int FocusTo() {
	Load();
	return State.focusTo;
}

void SetFocusTo(int value) {
	Load();
	State.focusTo = std::clamp(value, 0, 23);
	Save();
}

int OptProfile() {
	Load();
	return State.optProfile;
}

void SetOptProfile(int value) {
	Load();
	State.optProfile = std::clamp(value, 0, 3);
	Save();
}

int ThemeIndex() {
	Load();
	return State.themeIndex;
}

void SetThemeIndex(int value) {
	Load();
	State.themeIndex = std::clamp(value, 0, 4);
	Save();
}

int LocalPinOrder(uint64_t peerId) {
	Load();
	for (auto i = size_t(0); i != State.localPins.size(); ++i) {
		if (State.localPins[i] == peerId) {
			return int(i) + 1;
		}
	}
	return 0;
}

std::vector<uint64_t> LocalPins() {
	Load();
	return std::vector<uint64_t>(
		State.localPins.begin(),
		State.localPins.end());
}

bool ToggleLocalPinId(uint64_t peerId) {
	Load();
	const auto i = std::find(
		State.localPins.begin(),
		State.localPins.end(),
		peerId);
	const auto pinned = (i == State.localPins.end());
	if (pinned) {
		State.localPins.push_back(peerId);
	} else {
		State.localPins.erase(i);
	}
	Save();
	return pinned;
}

bool Glass() {
	Load();
	return State.glass;
}

void SetGlass(bool enabled) {
	Load();
	State.glass = enabled;
	Save();
}

int GlassDensity() {
	Load();
	return State.glassDensity;
}

void SetGlassDensity(int value) {
	Load();
	State.glassDensity = std::clamp(value, 0, 100);
	Save();
}

int GlassGlare() {
	Load();
	return State.glassGlare;
}

void SetGlassGlare(int value) {
	Load();
	State.glassGlare = std::clamp(value, 0, 100);
	Save();
}

qint64 LastUpdateCheck() {
	Load();
	return State.lastUpdateCheck;
}

void MarkUpdateChecked() {
	Load();
	State.lastUpdateCheck = QDateTime::currentSecsSinceEpoch();
	Save();
}

QString NotifiedVersion() {
	Load();
	return State.notifiedVersion;
}

void SetNotifiedVersion(const QString &version) {
	Load();
	State.notifiedVersion = version;
	Save();
}

bool IsNewerVersion(const QString &candidate, const QString &current) {
	const auto parse = [](QString text) {
		if (text.startsWith('v') || text.startsWith('V')) {
			text.remove(0, 1);
		}
		auto result = std::array<int, 4>{ 0, 0, 0, 0 };
		const auto parts = text.split('.');
		for (auto i = 0; i != 4 && i != int(parts.size()); ++i) {
			result[i] = parts[i].toInt();
		}
		return result;
	};
	return parse(candidate) > parse(current);
}

std::vector<uint64_t> SilentChats() {
	Load();
	return std::vector<uint64_t>(
		State.silentChats.begin(),
		State.silentChats.end());
}

int AutoLockMinutes() {
	Load();
	return State.autoLockMinutes;
}

void SetAutoLockMinutes(int minutes) {
	Load();
	State.autoLockMinutes = std::clamp(minutes, 0, 24 * 60);
	Save();
}

bool HasUnlockedState() {
	Load();
	return State.hiddenRevealed || !State.unlockedChats.empty();
}

int CacheClearDays() {
	Load();
	return State.cacheClearDays;
}

void SetCacheClearDays(int days) {
	Load();
	State.cacheClearDays = std::clamp(days, 0, 365);
	if (State.cacheClearDays && !State.lastCacheClear) {
		State.lastCacheClear = QDateTime::currentSecsSinceEpoch();
	}
	Save();
}

qint64 LastCacheClear() {
	Load();
	return State.lastCacheClear;
}

void MarkCacheCleared() {
	Load();
	State.lastCacheClear = QDateTime::currentSecsSinceEpoch();
	Save();
}

bool ExportSettings(const QString &path) {
	Load();
	Save();
	return QFile::exists(SettingsPath())
		&& (!QFile::exists(path) || QFile::remove(path))
		&& QFile::copy(SettingsPath(), path);
}

bool ImportSettings(const QString &path) {
	auto file = QFile(path);
	if (!file.open(QIODevice::ReadOnly)) {
		return false;
	}
	const auto document = QJsonDocument::fromJson(file.readAll());
	if (!document.isObject() || document.object().isEmpty()) {
		return false;
	}
	auto out = QSaveFile(SettingsPath());
	if (!out.open(QIODevice::WriteOnly)) {
		return false;
	}
	out.write(document.toJson());
	if (!out.commit()) {
		return false;
	}
	State = Values();
	Load();
	return true;
}

int AutoDeleteSeconds(uint64_t peerId) {
	Load();
	const auto i = State.autoDelete.find(peerId);
	return (i != State.autoDelete.end()) ? i->second : 0;
}

void SetAutoDeleteSeconds(uint64_t peerId, int seconds) {
	Load();
	if (seconds > 0) {
		State.autoDelete[peerId] = seconds;
	} else {
		State.autoDelete.erase(peerId);
	}
	Save();
}

std::vector<uint64_t> AutoDeleteChats() {
	Load();
	auto result = std::vector<uint64_t>();
	for (const auto &[id, seconds] : State.autoDelete) {
		result.push_back(id);
	}
	return result;
}

std::vector<ReadLaterItem> ReadLaterItems() {
	Load();
	return State.readLater;
}

bool IsReadLater(uint64_t peerId, int64_t msgId) {
	Load();
	for (const auto &item : State.readLater) {
		if (item.peerId == peerId && item.msgId == msgId) {
			return true;
		}
	}
	return false;
}

void AddReadLater(const ReadLaterItem &item) {
	Load();
	if (IsReadLater(item.peerId, item.msgId)) {
		return;
	}
	State.readLater.push_back(item);
	Save();
}

void RemoveReadLater(uint64_t peerId, int64_t msgId) {
	Load();
	std::erase_if(State.readLater, [&](const ReadLaterItem &item) {
		return item.peerId == peerId && item.msgId == msgId;
	});
	Save();
}

void ClearReadLater() {
	Load();
	State.readLater.clear();
	Save();
}

QString ExpandVariables(const QString &text) {
	static const auto kDays = std::array<QString, 7>{
		QString::fromUtf8("понедельник"),
		QString::fromUtf8("вторник"),
		QString::fromUtf8("среда"),
		QString::fromUtf8("четверг"),
		QString::fromUtf8("пятница"),
		QString::fromUtf8("суббота"),
		QString::fromUtf8("воскресенье"),
	};
	const auto now = QDateTime::currentDateTime();
	auto result = text;
	result.replace(
		QString::fromUtf8("{дата}"),
		now.date().toString(u"dd.MM.yyyy"_q));
	result.replace(
		QString::fromUtf8("{время}"),
		now.time().toString(u"HH:mm"_q));
	result.replace(
		QString::fromUtf8("{день}"),
		kDays[now.date().dayOfWeek() - 1]);
	return result;
}

void PrepareOutgoing(TextWithTags &text) {
	if (QuickReplies()) {
		const auto trimmed = text.text.trimmed();
		if (trimmed.startsWith('/') && !trimmed.contains(' ')) {
			const auto reply = FindQuickReply(trimmed);
			if (!reply.isEmpty()) {
				text = TextWithTags{
					.text = ExpandVariables(reply),
					.tags = {},
				};
			}
		}
	}
	if (CleanLinks()) {
		CleanLinksIn(text);
	}
}

} // namespace Inkogram
