// This file is part of Inkogram Desktop, based on AyuGram Desktop
// and Telegram Desktop. Licensed under GNU GPL v3.
//
// Разработано gDev
#include "inkogram/inkogram_extras.h"

#include "base/timer.h"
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
#include "ui/boxes/confirm_box.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/popup_menu.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtCore/QDateTime>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QUrl>
#include <QtGui/QDesktopServices>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtCore/QDir>
#include <QtCore/QStandardPaths>

#include <ctime>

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
	// Intentionally never destroyed: lives until the process exits.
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
