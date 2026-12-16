// This file is part of Inkogram Desktop, based on AyuGram Desktop
// and Telegram Desktop. Licensed under GNU GPL v3.
//
// Разработано gDev
#include "inkogram/inkogram_extras.h"

#include "base/timer.h"
#include "dialogs/dialogs_entry.h"
#include "history/history.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "main/main_session.h"
#include "ayu/ayu_settings.h"
#include "core/core_settings.h"
#include "window/themes/window_theme.h"
#include <QtCore/QTime>
#include "boxes/background_preview_box.h"
#include "data/data_wall_paper.h"
#include "ui/image/image.h"
#include "ui/image/image_prepare.h"
#include "ui/style/style_core.h"
#include "styles/palette.h"
#include "storage/cache/storage_cache_database.h"
#include "core/application.h"
#include "data/data_histories.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/view/history_view_element.h"
#include "inkogram/inkogram_lock_ui.h"
#include "inkogram/inkogram_version.h"
#include "inkogram/inkogram_settings.h"
#include "lang/lang_keys.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "settings/settings_common.h"
#include "ui/boxes/confirm_box.h"
#include "ui/effects/animation_value.h"
#include "ui/effects/animations.h"
#include "ui/layers/box_content.h"
#include "ui/layers/generic_box.h"
#include "ui/power_saving.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/popup_menu.h"
#include "ui/widgets/scroll_area.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtCore/QDateTime>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QUrl>
#include <QtGui/QDesktopServices>
#include <QtCore/QPointer>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QScrollBar>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtCore/QDir>
#include <QtCore/QStandardPaths>

#include <algorithm>
#include <cmath>
#include <ctime>
#include <memory>
#include <vector>

namespace Inkogram {
namespace {

constexpr auto kScanInterval = crl::time(30 * 1000);
constexpr auto kMaxPerScan = 20;
constexpr int kPeriods[] = { 0, 3600, 86400, 7 * 86400 };

[[nodiscard]] QString PeriodName(int seconds) {
	switch (seconds) {
	case 3600: return QString::fromUtf8("1 час");
	case 86400: return QString::fromUtf8("1 день");
	case 7 * 86400: return QString::fromUtf8("1 неделя");
	}
	return QString::fromUtf8("выкл");
}

[[nodiscard]] QString Shorten(QString text, int limit) {
	text = text.simplified();
	if (text.size() > limit) {
		text = text.left(limit - 1) + QChar(0x2026);
	}
	return text;
}

void ScanHistory(not_null<History*> history, int seconds) {
	const auto limit = int(std::time(nullptr)) - seconds;
	auto ids = MessageIdsList();
	for (const auto &block : history->blocks) {
		for (const auto &element : block->messages) {
			const auto item = element->data();
			if (item->out()
				&& item->isRegular()
				&& !item->isService()
				&& item->date() <= limit) {
				ids.push_back(item->fullId());
				if (int(ids.size()) >= kMaxPerScan) {
					break;
				}
			}
		}
		if (int(ids.size()) >= kMaxPerScan) {
			break;
		}
	}
	if (!ids.empty()) {
		history->owner().histories().deleteMessages(ids, true);
	}
}

void IdleLock() {
	const auto minutes = AutoLockMinutes();
	if (!minutes || !HasUnlockedState()) {
		return;
	}
	const auto last = Core::App().lastNonIdleTime();
	if (!last) {
		return;
	}
	const auto idle = crl::now() - last;
	if (idle >= crl::time(minutes) * 60 * 1000) {
		RelockAll();
		RefreshHiddenChats();
	}
}

void CacheClean() {
	const auto days = CacheClearDays();
	if (!days) {
		return;
	}
	const auto now = QDateTime::currentSecsSinceEpoch();
	if (now - LastCacheClear() < qint64(days) * 86400) {
		return;
	}
	for (const auto &account : Core::App().domain().orderedAccounts()) {
		if (const auto session = account->maybeSession()) {
			session->data().cacheBigFile().clear();
		}
	}
	MarkCacheCleared();
}

constexpr auto kWheelStep = 96;
constexpr auto kWheelDuration = crl::time(190);

void ApplyGlass();
void FocusTick();
void ApplyOptProfile();
void ApplyThemeIndex();
void MaybeShowWizard();

void ApplyAnimationMode() {
	const auto mode = AnimationMode();
	anim::SetSlowMultiplier((mode == 1) ? 2 : 1);
	anim::SetDisabled(
		(mode == 2) || PowerSaving::On(PowerSaving::kAnimations));
}

// Smoothing is limited to settings pages and dialog boxes: the chat
// message list has its own wheel handling that must stay untouched.
[[nodiscard]] bool InSmoothPlace(QWidget *widget) {
	for (; widget; widget = widget->parentWidget()) {
		if (dynamic_cast<Settings::AbstractSection*>(widget)
			|| dynamic_cast<Ui::BoxContent*>(widget)) {
			return true;
		}
	}
	return false;
}

// Turns jumpy mouse-wheel steps into one eased scroll animation.
class SmoothWheel final : public QObject {
public:
	bool eventFilter(QObject *object, QEvent *event) override {
		if (event->type() != QEvent::Wheel
			|| !SmoothScroll()
			|| anim::Disabled()) {
			return false;
		}
		const auto wheel = static_cast<QWheelEvent*>(event);
		const auto delta = wheel->angleDelta();
		if (wheel->phase() != Qt::NoScrollPhase
			|| !wheel->pixelDelta().isNull()
			|| wheel->modifiers() != Qt::NoModifier
			|| delta.x() != 0
			|| delta.y() == 0
			|| (delta.y() % 120) != 0) {
			// Touchpads, horizontal scroll and Ctrl/Shift combos go the usual way.
			return false;
		}
		auto widget = qobject_cast<QWidget*>(object);
		if (!InSmoothPlace(widget)) {
			return false;
		}
		for (; widget; widget = widget->parentWidget()) {
			const auto area = dynamic_cast<Ui::ScrollArea*>(widget);
			if (!area) {
				continue;
			}
			const auto max = area->scrollTopMax();
			if (max <= 0) {
				continue;
			}
			auto &state = stateFor(area);
			const auto base = state.animation.animating()
				? state.to
				: area->scrollTop();
			const auto steps = -(delta.y() / 120);
			if ((steps < 0 && base <= 0) || (steps > 0 && base >= max)) {
				continue;
			}
			state.from = area->scrollTop();
			state.to = std::clamp(base + steps * kWheelStep, 0, max);
			const auto state_ptr = &state;
			const auto guard = QPointer<Ui::ScrollArea>(area);
			state.animation.start([=](float64 value) {
				if (guard) {
					guard->verticalScrollBar()->setValue(
						state_ptr->from + int(std::round(
							(state_ptr->to - state_ptr->from) * value)));
				}
			}, 0., 1., kWheelDuration, anim::easeOutCubic);
			event->accept();
			return true;
		}
		return false;
	}

private:
	struct State {
		Ui::Animations::Simple animation;
		int from = 0;
		int to = 0;
	};

	State &stateFor(not_null<Ui::ScrollArea*> area) {
		auto &state = _states[area.get()];
		if (!state) {
			state = std::make_unique<State>();
			const auto raw = area.get();
			QObject::connect(raw, &QObject::destroyed, this, [=] {
				_states.erase(raw);
			});
		}
		return *state;
	}

	std::map<Ui::ScrollArea*, std::unique_ptr<State>> _states;

};

void AutoCheckUpdates() {
	if (!CheckUpdates()) {
		return;
	}
	const auto now = QDateTime::currentSecsSinceEpoch();
	if (now - LastUpdateCheck() < 86400) {
		return;
	}
	MarkUpdateChecked();
	CheckForUpdates(false);
}

void ScanAll() {
	AutoCheckUpdates();
	IdleLock();
	CacheClean();
	const auto chats = AutoDeleteChats();
	if (chats.empty()) {
		return;
	}
	for (const auto &account : Core::App().domain().orderedAccounts()) {
		const auto session = account->maybeSession();
		if (!session) {
			continue;
		}
		for (const auto id : chats) {
			const auto seconds = AutoDeleteSeconds(id);
			if (!seconds) {
				continue;
			}
			if (const auto history = session->data().historyLoaded(
					PeerId(PeerIdHelper(id)))) {
				ScanHistory(history, seconds);
			}
		}
	}
}

} // namespace

namespace {

int LocalPinOf(not_null<const Dialogs::Entry*> entry) {
	const auto history = entry->asHistory();
	return history ? LocalPinOrder(history->peer->id.value) : 0;
}

} // namespace

QString LocalPinLabel(not_null<Dialogs::Entry*> entry) {
	return LocalPinOf(entry)
		? QString::fromUtf8("Открепить локально")
		: QString::fromUtf8("Закрепить локально");
}

void ToggleLocalPin(
		not_null<Window::SessionController*> controller,
		not_null<Dialogs::Entry*> entry) {
	const auto history = entry->asHistory();
	if (!history) {
		return;
	}
	const auto before = LocalPins();
	ToggleLocalPinId(history->peer->id.value);
	auto changed = before;
	for (const auto id : LocalPins()) {
		if (std::find(changed.begin(), changed.end(), id) == changed.end()) {
			changed.push_back(id);
		}
	}
	auto &owner = controller->session().data();
	for (const auto id : changed) {
		const auto peerId = PeerId(PeerIdHelper{ id });
		if (const auto other = owner.historyLoaded(peerId)) {
			other->updateChatListSortPosition();
		}
	}
}

void StartBackgroundTasks() {
	Dialogs::SetLocalPinHook(&LocalPinOf);
	static auto started = false;
	if (started) {
		return;
	}
	started = true;
	ApplyAnimationMode();
	// The palette and the window appear later: apply visual settings
	// from the first timer tick after the main window exists.
	const auto focus = new base::Timer([] {
		static auto applied = false;
		if (!applied && Core::App().activePrimaryWindow()) {
			applied = true;
			ApplyOptProfile();
			ApplyThemeIndex();
			if (Glass()) {
				ApplyGlass();
			}
		}
		FocusTick();
		MaybeShowWizard();
	});
	focus->callEach(5 * crl::time(1000));
	// Intentionally never destroyed: live until the process exits.
	QGuiApplication::instance()->installEventFilter(new SmoothWheel);
	const auto timer = new base::Timer([] { ScanAll(); });
	timer->callEach(kScanInterval);
}

QString AutoDeleteLabel(uint64_t peerId) {
	return QString::fromUtf8("Автоудаление моих сообщений: ")
		+ PeriodName(AutoDeleteSeconds(peerId));
}

void CycleAutoDelete(uint64_t peerId) {
	const auto current = AutoDeleteSeconds(peerId);
	auto next = 0;
	for (auto i = 0; i != std::size(kPeriods); ++i) {
		if (kPeriods[i] == current) {
			next = kPeriods[(i + 1) % std::size(kPeriods)];
			break;
		}
	}
	SetAutoDeleteSeconds(peerId, next);
	if (next) {
		StartBackgroundTasks();
	}
}

bool ForwardNeedsWarning(const MessageIdsList &ids) {
	for (const auto &id : ids) {
		if (IsChatLocked(id.peer.value)) {
			return true;
		}
	}
	return false;
}

void AddReadLaterAction(
		not_null<Ui::PopupMenu*> menu,
		HistoryItem *item,
		not_null<Window::SessionController*> controller) {
	if (!item || !item->isRegular() || item->isLocal()) {
		return;
	}
	const auto plain = item->originalText().text;
	if (!plain.isEmpty()) {
		menu->addAction(
			QString::fromUtf8("Копировать без форматирования"),
			[=] {
				QGuiApplication::clipboard()->setText(plain);
				controller->showToast(
					QString::fromUtf8("Скопировано как простой текст"));
			});
	}
	const auto peerId = item->history()->peer->id.value;
	const auto msgId = int64_t(item->id.bare);
	const auto saved = IsReadLater(peerId, msgId);
	const auto text = Shorten(item->originalText().text, 60);
	menu->addAction(
		saved
			? QString::fromUtf8("Убрать из «Прочитать позже»")
			: QString::fromUtf8("Прочитать позже"),
		[=] {
			if (saved) {
				RemoveReadLater(peerId, msgId);
				controller->showToast(
					QString::fromUtf8("Убрано из списка"));
			} else {
				AddReadLater({
					.peerId = peerId,
					.msgId = msgId,
					.text = text.isEmpty()
						? QString::fromUtf8("(без текста)")
						: text,
				});
				controller->showToast(
					QString::fromUtf8("Добавлено в «Прочитать позже»"));
			}
		});
}

void ShowReadLater(not_null<Window::SessionController*> controller) {
	const auto items = ReadLaterItems();
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(QString::fromUtf8("Прочитать позже")));
		if (items.empty()) {
			box->addRow(object_ptr<Ui::LinkButton>(
				box,
				QString::fromUtf8("Список пуст. Добавляйте сообщения "
					"через контекстное меню.")));
		}
		for (const auto &entry : items) {
			const auto peer = controller->session().data().peerLoaded(
				PeerId(PeerIdHelper(entry.peerId)));
			const auto name = peer
				? peer->name()
				: QString::fromUtf8("Чат");
			const auto row = box->addRow(object_ptr<Ui::LinkButton>(
				box,
				Shorten(name + u": "_q + entry.text, 70)));
			row->setClickedCallback([=] {
				const auto peerId = entry.peerId;
				const auto msgId = entry.msgId;
				RemoveReadLater(peerId, msgId);
				box->closeBox();
				controller->showPeerHistory(
					PeerId(PeerIdHelper(peerId)),
					Window::SectionShow::Way::Forward,
					MsgId(msgId));
			});
		}
		if (!items.empty()) {
			box->addLeftButton(
				rpl::single(QString::fromUtf8("Очистить")),
				[=] {
					ClearReadLater();
					box->closeBox();
				});
		}
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

namespace {

[[nodiscard]] QString BackupPath() {
	return QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)
		+ u"/Inkogram-settings.json"_q;
}

[[nodiscard]] QString PeerTitle(
		not_null<Window::SessionController*> controller,
		uint64_t id) {
	const auto peer = controller->session().data().peerLoaded(
		PeerId(PeerIdHelper(id)));
	return peer ? peer->name() : (u"ID "_q + QString::number(id));
}

[[nodiscard]] QString MinutesText(int minutes) {
	return minutes
		? QString::fromUtf8("%1 мин").arg(minutes)
		: QString::fromUtf8("выкл");
}

[[nodiscard]] QString DaysText(int days) {
	return days
		? QString::fromUtf8("каждые %1 дн.").arg(days)
		: QString::fromUtf8("выкл");
}

void AskNumber(
		not_null<Window::SessionController*> controller,
		const QString &title,
		const QString &hint,
		int current,
		Fn<void(int)> apply) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(title));
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(hint),
			st::boxLabel));
		const auto field = box->addRow(object_ptr<Ui::InputField>(
			box,
			st::defaultInputField,
			rpl::single(QString::fromUtf8("Число, 0 — выключить")),
			QString::number(current)));
		box->setFocusCallback([=] {
			field->setFocusFast();
		});
		box->addButton(rpl::single(QString::fromUtf8("Сохранить")), [=] {
			auto ok = false;
			const auto value = field->getLastText().trimmed().toInt(&ok);
			if (!ok || value < 0) {
				field->showError();
				return;
			}
			apply(value);
			box->closeBox();
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}


// Glass: translucent bubbles and compose area, so a chat wallpaper
// shows through. Density 0..100 -> more transparent, glare 0..100 -> lighter.
struct GlassBase {
	QLatin1String name;
	QColor base;
	QRgb applied = 0;
};

void ApplyGlass() {
	static auto items = std::vector<GlassBase>{
		{ QLatin1String("msgInBg"), QColor() },
		{ QLatin1String("msgOutBg"), QColor() },
		{ QLatin1String("historyComposeAreaBg"), QColor() },
	};
	const auto colors = std::vector<QColor>{
		st::msgInBg->c,
		st::msgOutBg->c,
		st::historyComposeAreaBg->c,
	};
	const auto on = Glass();
	const auto density = GlassDensity();
	const auto glare = GlassGlare();
	for (auto i = size_t(0); i != items.size(); ++i) {
		auto &item = items[i];
		const auto current = colors[i];
		if (!item.base.isValid() || current.rgba() != item.applied) {
			item.base = current; // Theme changed: a new original color.
		}
		auto result = item.base;
		if (on) {
			const auto mix = (glare * 0.15) / 100.;
			const auto r = int(std::lround(
				result.red() + (255 - result.red()) * mix));
			const auto g = int(std::lround(
				result.green() + (255 - result.green()) * mix));
			const auto b = int(std::lround(
				result.blue() + (255 - result.blue()) * mix));
			const auto alpha = std::clamp(
				int(std::lround(255 - density * 1.8)),
				60,
				255);
			result = QColor(r, g, b, alpha);
		}
		item.applied = result.rgba();
		if (result.rgba() == current.rgba()) {
			continue;
		}
		style::main_palette::setColor(
			item.name,
			uchar(result.red()),
			uchar(result.green()),
			uchar(result.blue()),
			uchar(result.alpha()));
	}
	style::NotifyPaletteChanged();
}

void ShowWallpaperUrlBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(QString::fromUtf8("Обои по ссылке")));
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(QString::fromUtf8(
				"Прямая ссылка на картинку (jpg, png, webp).")),
			st::boxLabel));
		const auto field = box->addRow(object_ptr<Ui::InputField>(
			box,
			st::defaultInputField,
			rpl::single(QString::fromUtf8("https://…")),
			QString()));
		box->setFocusCallback([=] {
			field->setFocusFast();
		});
		box->addButton(rpl::single(QString::fromUtf8("Загрузить")), [=] {
			const auto url = QUrl::fromUserInput(
				field->getLastText().trimmed());
			if (!url.isValid()
				|| (url.scheme() != u"https"_q && url.scheme() != u"http"_q)) {
				field->showError();
				return;
			}
			box->closeBox();
			const auto manager = new QNetworkAccessManager();
			auto request = QNetworkRequest(url);
			request.setAttribute(
				QNetworkRequest::RedirectPolicyAttribute,
				QNetworkRequest::NoLessSafeRedirectPolicy);
			const auto reply = manager->get(request);
			QObject::connect(reply, &QNetworkReply::finished, [=] {
				const auto data = (reply->error() == QNetworkReply::NoError)
					? reply->readAll()
					: QByteArray();
				reply->deleteLater();
				manager->deleteLater();
				if (data.isEmpty() || data.size() > (30 * 1024 * 1024)) {
					controller->showToast(QString::fromUtf8(
						"Не удалось загрузить картинку"));
					return;
				}
				auto image = Images::Read({
					.content = data,
					.forceOpaque = true,
				}).image;
				if (image.isNull() || image.width() <= 0 || image.height() <= 0) {
					controller->showToast(QString::fromUtf8(
						"По ссылке не картинка"));
					return;
				}
				auto local = Data::CustomWallPaper();
				local.setLocalImageAsThumbnail(std::make_shared<Image>(
					std::move(image)));
				controller->show(
					Box<BackgroundPreviewBox>(controller, local));
			});
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}


// ---- Optimization profiles ----
void ApplyOptProfile() {
	const auto profile = OptProfile();
	if (!profile) {
		return;
	}
	auto flags = PowerSaving::Flags();
	if (profile == 1) {
		flags = PowerSaving::Flags::from_raw(
			uint32(PowerSaving::kAll & ~uint32(PowerSaving::kCalls)));
	} else if (profile == 2) {
		flags = PowerSaving::kStickersPanel
			| PowerSaving::kEmojiPanel
			| PowerSaving::kEmojiReactions
			| PowerSaving::kEmojiStatus
			| PowerSaving::kChatSpoiler
			| PowerSaving::kChatEffects;
	}
	PowerSaving::Set(flags);
	Core::App().saveSettingsDelayed();
}

// ---- Focus mode ----
bool InFocusWindow() {
	const auto from = FocusFrom();
	const auto to = FocusTo();
	if (from == to) {
		return false;
	}
	const auto hour = QTime::currentTime().hour();
	return (from < to)
		? (hour >= from && hour < to)
		: (hour >= from || hour < to);
}

void FocusTick() {
	const auto wanted = FocusManual() || (FocusAuto() && InFocusWindow());
	const auto active = FocusActive();
	auto &settings = Core::App().settings();
	if (wanted && !active) {
		SetFocusSavedSound(settings.soundNotify());
		SetFocusSavedDesktop(settings.desktopNotify());
		SetFocusActive(true);
		if (FocusSound()) {
			settings.setSoundNotify(false);
		}
		if (FocusDesktop()) {
			settings.setDesktopNotify(false);
		}
		Core::App().saveSettingsDelayed();
	} else if (!wanted && active) {
		if (FocusSound()) {
			settings.setSoundNotify(FocusSavedSound());
		}
		if (FocusDesktop()) {
			settings.setDesktopNotify(FocusSavedDesktop());
		}
		SetFocusActive(false);
		Core::App().saveSettingsDelayed();
	}
}

// ---- Color themes (palette presets over the current theme) ----
struct ThemeDef {
	const char *name;
	const char *bg;
	const char *over;
	const char *panel;
	const char *in;
	const char *out;
	const char *accent;
	const char *sub;
};

const ThemeDef kThemes[] = {
	{ "По умолчанию (Inkogram)", nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr },
	{ "Графит", "#1b1c20", "#26282d", "#202227", "#25272c", "#3b4150", "#7c8cff", "#8a8f9c" },
	{ "Полночь", "#0e1524", "#18233a", "#121b2d", "#16213a", "#1f3a6b", "#4d8dff", "#7c8aa8" },
	{ "Лес", "#111a16", "#1b2a23", "#15211b", "#1a2a22", "#1f5a42", "#3fae7a", "#7f9a8c" },
	{ "Закат", "#1f1715", "#2e211d", "#251b18", "#2c201c", "#6b3a26", "#e0804a", "#a58b80" },
};

void SetPaletteColor(const char *name, const QColor &c) {
	style::main_palette::setColor(
		QLatin1String(name),
		uchar(c.red()),
		uchar(c.green()),
		uchar(c.blue()),
		uchar(255));
}

void ApplyThemeIndex() {
	const auto index = ThemeIndex();
	if (index <= 0 || index >= int(std::size(kThemes))) {
		return;
	}
	const auto &t = kThemes[index];
	const auto bg = QColor(QLatin1String(t.bg));
	const auto over = QColor(QLatin1String(t.over));
	const auto panel = QColor(QLatin1String(t.panel));
	const auto in = QColor(QLatin1String(t.in));
	const auto out = QColor(QLatin1String(t.out));
	const auto accent = QColor(QLatin1String(t.accent));
	const auto sub = QColor(QLatin1String(t.sub));
	const auto dim = accent.darker(150);
	SetPaletteColor("windowBg", bg);
	SetPaletteColor("windowBgOver", over);
	SetPaletteColor("windowBgRipple", over);
	SetPaletteColor("windowBgActive", accent.darker(125));
	SetPaletteColor("windowSubTextFg", sub);
	SetPaletteColor("windowActiveTextFg", accent);
	SetPaletteColor("dialogsBg", bg);
	SetPaletteColor("dialogsBgOver", over);
	SetPaletteColor("dialogsBgActive", out);
	SetPaletteColor("dialogsTextFg", sub);
	SetPaletteColor("dialogsTextFgOver", sub.lighter(120));
	SetPaletteColor("msgInBg", in);
	SetPaletteColor("msgOutBg", out);
	SetPaletteColor("msgInBgSelected", dim);
	SetPaletteColor("msgOutBgSelected", dim);
	SetPaletteColor("historyComposeAreaBg", panel);
	SetPaletteColor("titleBg", panel);
	SetPaletteColor("titleBgActive", panel);
	SetPaletteColor("sideBarBg", bg.darker(120));
	SetPaletteColor("menuBg", bg);
	SetPaletteColor("boxBg", bg);
	SetPaletteColor("activeButtonBg", accent.darker(125));
	SetPaletteColor("historyLinkInFg", accent.lighter(115));
	SetPaletteColor("historyLinkOutFg", accent.lighter(130));
	SetPaletteColor("msgOutDateFg", sub.lighter(120));
	SetPaletteColor("msgInDateFg", sub);
	SetPaletteColor("historyToDownBg", panel);
	style::NotifyPaletteChanged();
	Window::Theme::Background()->appliedEditedPalette();
	if (Glass()) {
		ApplyGlass();
	}
}

// ---- First run wizard ----
struct WizardOption {
	QString text;
	Fn<void()> apply;
};

struct WizardStep {
	QString title;
	QString text;
	std::vector<WizardOption> options;
};

std::vector<WizardStep> WizardSteps() {
	auto steps = std::vector<WizardStep>();
	{
		auto step = WizardStep{
			QString::fromUtf8("Цветовая тема"),
			QString::fromUtf8("Выберите оформление. Позже можно сменить в «Настройках Inkogram»."),
		};
		for (auto i = 1; i != int(std::size(kThemes)); ++i) {
			step.options.push_back({
				QString::fromUtf8(kThemes[i].name),
				[=] { SetThemeIndex(i); ApplyThemeIndex(); },
			});
		}
		steps.push_back(std::move(step));
	}
	steps.push_back({
		QString::fromUtf8("Стекло"),
		QString::fromUtf8("Полупрозрачные пузыри и панель ввода, обои просвечивают."),
		{
			{ QString::fromUtf8("Включить"), [] { SetGlass(true); ApplyGlass(); } },
			{ QString::fromUtf8("Не нужно"), [] { SetGlass(false); ApplyGlass(); } },
		},
	});
	steps.push_back({
		QString::fromUtf8("Анимации"),
		QString::fromUtf8("Как должен двигаться интерфейс."),
		{
			{ QString::fromUtf8("Обычные"), [] { SetAnimationMode(0); ApplyAnimationMode(); } },
			{ QString::fromUtf8("Плавные (медленнее)"), [] { SetAnimationMode(1); ApplyAnimationMode(); } },
			{ QString::fromUtf8("Выключить"), [] { SetAnimationMode(2); ApplyAnimationMode(); } },
		},
	});
	steps.push_back({
		QString::fromUtf8("Оптимизация"),
		QString::fromUtf8("Профиль нагрузки: выключает тяжёлые эффекты."),
		{
			{ QString::fromUtf8("Баланс"), [] { SetOptProfile(2); ApplyOptProfile(); } },
			{ QString::fromUtf8("Максимум скорости"), [] { SetOptProfile(1); ApplyOptProfile(); } },
			{ QString::fromUtf8("Красота"), [] { SetOptProfile(3); ApplyOptProfile(); } },
		},
	});
	steps.push_back({
		QString::fromUtf8("Режим фокуса"),
		QString::fromUtf8("Автоматически отключать звук и уведомления ночью (с 23:00 до 08:00). Время меняется в настройках."),
		{
			{ QString::fromUtf8("Включить автоматически"), [] { SetFocusAuto(true); } },
			{ QString::fromUtf8("Не нужно"), [] { SetFocusAuto(false); } },
		},
	});
	steps.push_back({
		QString::fromUtf8("Прокрутка"),
		QString::fromUtf8("Плавная прокрутка колесом мыши в настройках и окнах."),
		{
			{ QString::fromUtf8("Плавная"), [] { SetSmoothScroll(true); } },
			{ QString::fromUtf8("Обычная"), [] { SetSmoothScroll(false); } },
		},
	});
	steps.push_back({
		QString::fromUtf8("Готово"),
		QString::fromUtf8("Остальное — в «Настройки Inkogram»: шрифты, обои по ссылке, закрытые чаты, автоудаление и другое."),
		{
			{ QString::fromUtf8("Закончить"), [] {} },
		},
	});
	return steps;
}

void ShowWizardStep(
		not_null<Window::SessionController*> controller,
		int index) {
	static const auto steps = WizardSteps();
	if (index >= int(steps.size())) {
		return;
	}
	const auto &step = steps[index];
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(
			QString::fromUtf8("Шаг ")
				+ QString::number(index + 1)
				+ QString::fromUtf8(" из ")
				+ QString::number(int(steps.size()))
				+ QString::fromUtf8(": ")
				+ step.title));
		box->addRow(
			object_ptr<Ui::FlatLabel>(
				box,
				rpl::single(step.text),
				st::boxLabel),
			st::boxRowPadding);
		for (const auto &option : step.options) {
			const auto link = box->addRow(
				object_ptr<Ui::LinkButton>(box, option.text),
				st::boxRowPadding);
			link->setClickedCallback([=, apply = option.apply] {
				apply();
				box->closeBox();
				if (index + 1 < int(steps.size())) {
					ShowWizardStep(controller, index + 1);
				}
			});
		}
		box->addButton(
			rpl::single(QString::fromUtf8("Пропустить")),
			[=] {
				box->closeBox();
				if (index + 1 < int(steps.size())) {
					ShowWizardStep(controller, index + 1);
				}
			});
	}));
}

void MaybeShowWizard() {
	if (WizardDone()) {
		return;
	}
	const auto window = Core::App().activePrimaryWindow();
	const auto controller = window ? window->sessionController() : nullptr;
	if (!controller) {
		return;
	}
	SetWizardDone(true);
	ShowWizardStep(controller, 0);
}

// ---- Fonts (system fonts that ship with Windows) ----
void ShowFontBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(QString::fromUtf8("Шрифт (потребуется перезапуск)")));
		static const char *fonts[] = {
			"", "Segoe UI", "Arial", "Calibri", "Consolas", "Verdana",
			"Tahoma", "Trebuchet MS", "Georgia", "Cambria", "Comic Sans MS",
		};
		for (const auto name : fonts) {
			const auto family = QString::fromUtf8(name);
			const auto link = box->addRow(
				object_ptr<Ui::LinkButton>(
					box,
					family.isEmpty()
						? QString::fromUtf8("По умолчанию")
						: family),
				st::boxRowPadding);
			link->setClickedCallback([=] {
				Core::App().settings().setCustomFontFamily(family);
				Core::App().saveSettings();
				Core::Restart();
			});
		}
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

} // namespace

void ShowSettingsHub(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		const auto reopen = [=] {
			box->closeBox();
			ShowSettingsHub(controller);
		};
		const auto addTitle = [=](const QString &text) {
			box->addRow(
				object_ptr<Ui::FlatLabel>(
					box,
					rpl::single(text),
					st::boxLabel),
				st::boxRowPadding);
		};
		const auto addLink = [=](
				const QString &text,
				Fn<void()> callback) {
			const auto link = box->addRow(
				object_ptr<Ui::LinkButton>(box, Shorten(text, 70)),
				st::boxRowPadding);
			link->setClickedCallback(std::move(callback));
		};
		box->setTitle(rpl::single(QString::fromUtf8("Настройки Inkogram")));

		addTitle(QString::fromUtf8("Закрытые чаты (нажмите, чтобы снять пароль)"));
		const auto locked = LockedChats();
		if (locked.empty()) {
			addTitle(QString::fromUtf8("нет"));
		}
		for (const auto id : locked) {
			const auto peer = controller->session().data().peerLoaded(
				PeerId(PeerIdHelper(id)));
			addLink(PeerTitle(controller, id), [=] {
				if (peer) {
					box->closeBox();
					ToggleChatLock(controller, peer);
				}
			});
		}

		addTitle(QString::fromUtf8("Отправка без звука (нажмите, чтобы выключить)"));
		auto any = false;
		for (const auto &id : SilentChats()) {
			any = true;
			addLink(PeerTitle(controller, id), [=] {
				SetChatSilent(id, false);
				reopen();
			});
		}
		if (!any) {
			addTitle(QString::fromUtf8("нет"));
		}

		addTitle(QString::fromUtf8("Автоудаление (нажмите, чтобы выключить)"));
		const auto deleting = AutoDeleteChats();
		if (deleting.empty()) {
			addTitle(QString::fromUtf8("нет"));
		}
		for (const auto id : deleting) {
			addLink(
				PeerTitle(controller, id)
					+ u" — "_q
					+ PeriodName(AutoDeleteSeconds(id)),
				[=] {
					SetAutoDeleteSeconds(id, 0);
					reopen();
				});
		}

		addTitle(QString::fromUtf8("Таймеры"));
		addLink(
			QString::fromUtf8("Автоблокировка закрытых чатов: ")
				+ MinutesText(AutoLockMinutes()),
			[=] {
				box->closeBox();
				AskNumber(
					controller,
					QString::fromUtf8("Автоблокировка"),
					QString::fromUtf8("Через сколько минут бездействия "
						"закрытые чаты блокируются снова."),
					AutoLockMinutes(),
					[=](int value) {
						SetAutoLockMinutes(value);
						ShowSettingsHub(controller);
					});
			});
		addLink(
			QString::fromUtf8("Очистка кэша медиа: ")
				+ DaysText(CacheClearDays()),
			[=] {
				box->closeBox();
				AskNumber(
					controller,
					QString::fromUtf8("Очистка кэша"),
					QString::fromUtf8("Раз в сколько дней очищать кэш "
						"скачанных медиа. Папка загрузок не затрагивается."),
					CacheClearDays(),
					[=](int value) {
						SetCacheClearDays(value);
						ShowSettingsHub(controller);
					});
			});

		addTitle(QString::fromUtf8("Анимации"));
		addLink(
			QString::fromUtf8("Плавная прокрутка колесом мыши: ")
				+ (SmoothScroll()
					? QString::fromUtf8("вкл")
					: QString::fromUtf8("выкл")),
			[=] {
				SetSmoothScroll(!SmoothScroll());
				reopen();
			});
		addLink(
			QString::fromUtf8("Анимации интерфейса: ")
				+ ((AnimationMode() == 0)
					? QString::fromUtf8("обычные")
					: (AnimationMode() == 1)
					? QString::fromUtf8("плавные (медленнее)")
					: QString::fromUtf8("выключены")),
			[=] {
				SetAnimationMode((AnimationMode() + 1) % 3);
				ApplyAnimationMode();
				reopen();
			});

		addTitle(QString::fromUtf8("Удалённые сообщения"));
		addLink(
			QString::fromUtf8("Сохранять удалённые сообщения: ")
				+ (AyuSettings::getInstance().saveDeletedMessages()
					? QString::fromUtf8("вкл")
					: QString::fromUtf8("выкл")),
			[=] {
				auto &ayu = AyuSettings::getInstance();
				ayu.setSaveDeletedMessages(!ayu.saveDeletedMessages());
				reopen();
			});

		addTitle(QString::fromUtf8("Темы и шрифт"));
		addLink(
			QString::fromUtf8("Цветовая тема: ")
				+ QString::fromUtf8(kThemes[ThemeIndex()].name),
			[=] {
				const auto next = (ThemeIndex() + 1)
					% int(std::size(kThemes));
				SetThemeIndex(next);
				if (next == 0) {
					Core::Restart();
					return;
				}
				ApplyThemeIndex();
				reopen();
			});
		addLink(QString::fromUtf8("Шрифт интерфейса…"), [=] {
			ShowFontBox(controller);
		});

		addTitle(QString::fromUtf8("Оптимизация"));
		addLink(
			QString::fromUtf8("Профиль: ")
				+ ((OptProfile() == 0)
					? QString::fromUtf8("свой (не менять)")
					: (OptProfile() == 1)
					? QString::fromUtf8("максимум скорости")
					: (OptProfile() == 2)
					? QString::fromUtf8("баланс")
					: QString::fromUtf8("красота")),
			[=] {
				SetOptProfile((OptProfile() + 1) % 4);
				if (OptProfile() == 3) {
					PowerSaving::Set(PowerSaving::Flags());
					Core::App().saveSettingsDelayed();
				}
				ApplyOptProfile();
				reopen();
			});

		addTitle(QString::fromUtf8("Режим фокуса"));
		const auto onoff = [](bool v) {
			return v ? QString::fromUtf8("вкл") : QString::fromUtf8("выкл");
		};
		addLink(QString::fromUtf8("Фокус сейчас: ") + onoff(FocusManual()), [=] {
			SetFocusManual(!FocusManual());
			FocusTick();
			reopen();
		});
		addLink(QString::fromUtf8("Автоматически по времени: ") + onoff(FocusAuto()), [=] {
			SetFocusAuto(!FocusAuto());
			FocusTick();
			reopen();
		});
		addLink(
			QString::fromUtf8("Начало (час): ") + QString::number(FocusFrom()),
			[=] {
				SetFocusFrom((FocusFrom() + 1) % 24);
				FocusTick();
				reopen();
			});
		addLink(
			QString::fromUtf8("Конец (час): ") + QString::number(FocusTo()),
			[=] {
				SetFocusTo((FocusTo() + 1) % 24);
				FocusTick();
				reopen();
			});
		addLink(QString::fromUtf8("Отключать звук: ") + onoff(FocusSound()), [=] {
			SetFocusSound(!FocusSound());
			reopen();
		});
		addLink(QString::fromUtf8("Отключать всплывающие уведомления: ") + onoff(FocusDesktop()), [=] {
			SetFocusDesktop(!FocusDesktop());
			reopen();
		});
		addLink(QString::fromUtf8("Показать мастер первого запуска ещё раз"), [=] {
			box->closeBox();
			ShowWizardStep(controller, 0);
		});

		addTitle(QString::fromUtf8("Обои и стекло"));
		addLink(QString::fromUtf8("Обои по ссылке на картинку…"), [=] {
			ShowWallpaperUrlBox(controller);
		});
		addLink(
			QString::fromUtf8("Стекло (прозрачные панели): ")
				+ (Glass()
					? QString::fromUtf8("вкл")
					: QString::fromUtf8("выкл")),
			[=] {
				SetGlass(!Glass());
				ApplyGlass();
				reopen();
			});
		addLink(
			QString::fromUtf8("Плотность стекла: ")
				+ QString::number(GlassDensity()) + u"%"_q,
			[=] {
				SetGlassDensity((GlassDensity() + 20) % 120);
				ApplyGlass();
				reopen();
			});
		addLink(
			QString::fromUtf8("Блики: ")
				+ QString::number(GlassGlare()) + u"%"_q,
			[=] {
				SetGlassGlare((GlassGlare() + 20) % 120);
				ApplyGlass();
				reopen();
			});

		addTitle(QString::fromUtf8("Обновления"));
		addLink(
			QString::fromUtf8("Проверять обновления раз в сутки: ")
				+ (CheckUpdates()
					? QString::fromUtf8("вкл")
					: QString::fromUtf8("выкл")),
			[=] {
				SetCheckUpdates(!CheckUpdates());
				reopen();
			});
		addLink(
			QString::fromUtf8("Проверить сейчас (версия ")
				+ QString::fromLatin1(INKOGRAM_VERSION)
				+ QString::fromUtf8(")"),
			[=] {
				CheckForUpdates(true);
			});

		addTitle(QString::fromUtf8("Резервная копия"));
		addLink(QString::fromUtf8("Экспорт настроек на рабочий стол"), [=] {
			controller->showToast(ExportSettings(BackupPath())
				? QString::fromUtf8("Сохранено: Inkogram-settings.json "
					"на рабочем столе")
				: QString::fromUtf8("Не удалось сохранить файл"));
		});
		addLink(QString::fromUtf8("Импорт настроек с рабочего стола"), [=] {
			if (ImportSettings(BackupPath())) {
				RefreshHiddenChats();
				controller->showToast(
					QString::fromUtf8("Настройки загружены"));
				reopen();
			} else {
				controller->showToast(QString::fromUtf8(
					"Файл Inkogram-settings.json на рабочем столе "
					"не найден или повреждён"));
			}
		});
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

void CheckForUpdates(bool manual) {
	static auto manager = new QNetworkAccessManager();
	auto request = QNetworkRequest(QUrl(
		u"https://api.github.com/repos/gdev49df/inkogram/releases/latest"_q));
	request.setHeader(
		QNetworkRequest::UserAgentHeader,
		QByteArray("Inkogram/" INKOGRAM_VERSION));
	const auto reply = manager->get(request);
	QObject::connect(reply, &QNetworkReply::finished, [=] {
		reply->deleteLater();
		const auto window = Core::App().activeWindow();
		const auto controller = window ? window->sessionController() : nullptr;
		const auto toast = [=](const QString &text) {
			if (manual && controller) {
				controller->showToast(text);
			}
		};
		if (reply->error() != QNetworkReply::NoError) {
			toast(QString::fromUtf8("Не удалось проверить обновления"));
			return;
		}
		const auto object = QJsonDocument::fromJson(
			reply->readAll()).object();
		const auto tag = object.value(u"tag_name"_q).toString();
		const auto url = object.value(u"html_url"_q).toString();
		if (tag.isEmpty()
			|| !url.startsWith(u"https://github.com/gdev49df/inkogram/"_q)) {
			toast(QString::fromUtf8("Релизов пока нет"));
			return;
		}
		if (!IsNewerVersion(tag, QString::fromLatin1(INKOGRAM_VERSION))) {
			toast(QString::fromUtf8("У вас последняя версия: ")
				+ QString::fromLatin1(INKOGRAM_VERSION));
			return;
		}
		if (!manual && NotifiedVersion() == tag) {
			return;
		}
		SetNotifiedVersion(tag);
		if (!controller) {
			return;
		}
		controller->show(Ui::MakeConfirmBox({
			.text = QString::fromUtf8("Вышла новая версия Inkogram: ")
				+ tag
				+ QString::fromUtf8(". Открыть страницу загрузки?"),
			.confirmed = [=](Fn<void()> &&close) {
				QDesktopServices::openUrl(QUrl(url));
				close();
			},
			.confirmText = QString::fromUtf8("Скачать"),
		}));
	});
}

} // namespace Inkogram
