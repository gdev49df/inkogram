// This file is part of Inkogram Desktop, based on AyuGram Desktop
// and Telegram Desktop. Licensed under GNU GPL v3.
//
// Разработано gDev
#include "inkogram/inkogram_extras.h"

#include "base/timer.h"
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

void StartBackgroundTasks() {
	static auto started = false;
	if (started) {
		return;
	}
	started = true;
	ApplyAnimationMode();
	if (Glass()) {
		ApplyGlass();
	}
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
