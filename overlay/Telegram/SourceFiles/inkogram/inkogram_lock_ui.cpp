// This file is part of Inkogram Desktop, based on AyuGram Desktop
// and Telegram Desktop. Licensed under GNU GPL v3.
//
// Разработано gDev
#include "inkogram/inkogram_lock_ui.h"

#include "base/weak_ptr.h"
#include "core/application.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/history.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "inkogram/inkogram_settings.h"
#include "lang/lang_keys.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/fields/password_input.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/padding_wrap.h"
#include "window/window_session_controller.h"

#include "styles/style_layers.h"
#include "styles/style_settings.h"

namespace Inkogram {
namespace {

constexpr auto kMinPasswordLength = 4;

void PasswordBox(
		not_null<Ui::GenericBox*> box,
		const QString &title,
		const QString &description,
		bool confirm,
		Fn<bool(const QString &)> check,
		Fn<void(const QString &)> done) {
	box->setTitle(rpl::single(title));
	box->addRow(
		object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(description),
			st::boxLabel),
		st::boxRowPadding);

	const auto fieldHeight = st::settingLocalPasscodeInputField.heightMin;
	const auto addField = [&](const QString &placeholder) {
		const auto row = box->addRow(
			object_ptr<Ui::FixedHeightWidget>(box, fieldHeight),
			st::boxRowPadding);
		const auto field = Ui::CreateChild<Ui::PasswordInput>(
			row,
			st::settingLocalPasscodeInputField,
			rpl::single(placeholder));
		row->widthValue(
		) | rpl::on_next([=](int width) {
			field->setGeometry(0, 0, width, fieldHeight);
		}, field->lifetime());
		return field;
	};
	const auto first = addField(QString::fromUtf8("Пароль"));
	const auto second = confirm
		? addField(QString::fromUtf8("Повторите пароль"))
		: static_cast<Ui::PasswordInput*>(nullptr);
	const auto error = box->addRow(
		object_ptr<Ui::FlatLabel>(
			box,
			QString(),
			st::settingLocalPasscodeError),
		st::boxRowPadding);
	error->hide();

	const auto fail = [=](
			not_null<Ui::PasswordInput*> field,
			const QString &text) {
		error->setText(text);
		error->show();
		field->setFocus();
		field->showError();
		field->selectAll();
	};
	const auto submit = [=] {
		const auto typed = first->text();
		if (confirm) {
			if (typed.size() < kMinPasswordLength) {
				fail(first, QString::fromUtf8("Минимум 4 символа"));
			} else if (typed != second->text()) {
				fail(second, QString::fromUtf8("Пароли не совпадают"));
			} else {
				done(typed);
				box->closeBox();
			}
		} else if (!check(typed)) {
			fail(first, QString::fromUtf8("Неверный пароль"));
		} else {
			done(typed);
			box->closeBox();
		}
	};
	const auto hideError = [=] {
		error->hide();
	};
	QObject::connect(first, &Ui::MaskedInputField::changed, hideError);
	if (second) {
		QObject::connect(second, &Ui::MaskedInputField::changed, hideError);
		QObject::connect(first, &Ui::MaskedInputField::submitted, [=] {
			second->setFocus();
		});
		QObject::connect(second, &Ui::MaskedInputField::submitted, submit);
	} else {
		QObject::connect(first, &Ui::MaskedInputField::submitted, submit);
	}
	box->setFocusCallback([=] {
		first->setFocusFast();
	});
	box->addButton(rpl::single(QString::fromUtf8("Готово")), submit);
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
}

} // namespace

void AskUnlockChat(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer,
		Fn<void()> unlocked) {
	const auto id = peer->id.value;
	controller->show(Box(
		PasswordBox,
		QString::fromUtf8("Закрытый чат"),
		QString::fromUtf8("Введите пароль, чтобы открыть этот чат."),
		false,
		[](const QString &typed) { return CheckChatPassword(typed); },
		[=](const QString &) {
			MarkChatUnlocked(id);
			unlocked();
		}));
}

void RefreshHiddenChats(uint64_t extraPeerId) {
	auto ids = LockedChats();
	if (extraPeerId) {
		ids.push_back(extraPeerId);
	}
	for (const auto &account : Core::App().domain().orderedAccounts()) {
		const auto session = account->maybeSession();
		if (!session) {
			continue;
		}
		for (const auto id : ids) {
			if (const auto history = session->data().historyLoaded(
					PeerId(PeerIdHelper(id)))) {
				history->updateChatListExistence();
			}
		}
	}
}

void ToggleHiddenChats(not_null<Window::SessionController*> controller) {
	if (HiddenRevealed()) {
		SetHiddenRevealed(false);
		RefreshHiddenChats();
		controller->showToast(QString::fromUtf8("Закрытые чаты скрыты"));
		return;
	} else if (!HasChatPassword() || LockedChats().empty()) {
		controller->showToast(
			QString::fromUtf8("Нет закрытых чатов"));
		return;
	}
	controller->show(Box(
		PasswordBox,
		QString::fromUtf8("Скрытые чаты"),
		QString::fromUtf8("Введите пароль, чтобы показать закрытые чаты в списке."),
		false,
		[](const QString &typed) { return CheckChatPassword(typed); },
		[=](const QString &) {
			for (const auto id : LockedChats()) {
				MarkChatUnlocked(id);
			}
			SetHiddenRevealed(true);
			RefreshHiddenChats();
		}));
}

void ToggleChatLock(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto id = peer->id.value;
	if (IsChatLocked(id)) {
		controller->show(Box(
			PasswordBox,
			QString::fromUtf8("Снять пароль с чата"),
			QString::fromUtf8("Введите пароль, чтобы чат снова открывался без него."),
			false,
			[](const QString &typed) { return CheckChatPassword(typed); },
			[=](const QString &) {
				RemoveChatLock(id);
				RefreshHiddenChats(id);
			}));
	} else if (HasChatPassword()) {
		LockChat(id);
		RefreshHiddenChats();
		controller->showToast(QString::fromUtf8("Чат закрыт паролем"));
	} else {
		controller->show(Box(
			PasswordBox,
			QString::fromUtf8("Пароль для закрытых чатов"),
			QString::fromUtf8("Придумайте пароль. Он один на все закрытые чаты. "
				"Если забудете, снять защиту будет нельзя."),
			true,
			Fn<bool(const QString &)>(),
			[=](const QString &typed) {
				SetChatPassword(typed);
				LockChat(id);
				RefreshHiddenChats();
			}));
	}
}

} // namespace Inkogram
