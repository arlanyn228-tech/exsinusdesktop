/*
This file is part of ExsinusGram DESKTOP, based on Telegram Desktop.
License: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "settings/sections/settings_exsinus.h"

#include "data/data_changes.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "exsinus/exsinus_avatar.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "settings/sections/settings_main.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "settings/settings_common_session.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/ui_utility.h"
#include "ui/userpic_view.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_menu_icons.h"
#include "styles/style_basic.h"
#include "styles/style_settings.h"

#include <QtGui/QMouseEvent>

namespace Settings {
namespace {

using namespace Builder;

void Apply(not_null<UserData*> self, ::Exsinus::Look look) {
	::Exsinus::SaveLook(look);
	self->session().changes().peerUpdated(
		self,
		Data::PeerUpdate::Flag::Photo);
}

constexpr auto kColumns = 4;
constexpr auto kCell = 92;

// Сетка форм с живым предпросмотром на моей аватарке.
class Picker final : public Ui::RpWidget {
public:
	Picker(QWidget *parent, not_null<UserData*> self)
	: RpWidget(parent)
	, _self(self)
	, _view(self->createUserpicView()) {
		resize(width(), 2 * kCell);
		setCursor(style::cur_pointer);
		self->session().downloaderTaskFinished(
		) | rpl::on_next([=] { update(); }, lifetime());
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto ratio = style::DevicePixelRatio();
		const auto names = std::array{
			u"Круг"_q, u"Сквиркл"_q, u"Ромб"_q, u"Звезда"_q,
			u"Клевер"_q, u"Печенька"_q, u"Сердце"_q, u"Гекс"_q };
		const auto current = ::Exsinus::LookOf(_self);
		const auto w = width() / kColumns;
		for (auto i = 0; i != ::Exsinus::kShapes; ++i) {
			const auto x = (i % kColumns) * w;
			const auto y = (i / kColumns) * kCell;
			const auto photo = QRect(x + (w - 60) / 2, y + 6, 60, 60);
			p.drawImage(photo, ::Exsinus::Userpic(
				_self,
				_view,
				60 * ratio,
				{ i, current.frame }));
			::Exsinus::PaintFrame(p, photo, { i, current.frame });
			p.setPen((i == current.shape)
				? st::windowActiveTextFg
				: st::windowSubTextFg);
			p.setFont(st::normalFont);
			p.drawText(
				QRect(x, y + 70, w, 20),
				Qt::AlignCenter,
				names[i]);
		}
	}

	void mousePressEvent(QMouseEvent *e) override {
		const auto column = e->pos().x() / std::max(width() / kColumns, 1);
		const auto index = (e->pos().y() / kCell) * kColumns + column;
		if (column < kColumns && index >= 0 && index < ::Exsinus::kShapes) {
			Apply(_self, { index, ::Exsinus::LookOf(_self).frame });
			update();
		}
	}

private:
	const not_null<UserData*> _self;
	Ui::PeerUserpicView _view;

};

class Exsinus : public Section<Exsinus> {
public:
	Exsinus(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

};

class Client : public Section<Client> {
public:
	Client(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

};

class Shapes : public Section<Shapes> {
public:
	Shapes(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

};

const auto kMeta = BuildHelper({
	.id = Exsinus::Id(),
	.parentId = MainId(),
	.title = &tr::lng_settings_exsinus,
	.icon = &st::menuIconFave,
}, [](SectionBuilder &builder) {
	builder.addSkip();
	builder.addSectionButton({
		.title = tr::lng_settings_exsinus_client(),
		.targetSection = Client::Id(),
		.icon = { &st::menuIconFave },
		.keywords = { u"avatar"_q, u"аватар"_q, u"рамка"_q },
	});
});

const auto kClientMeta = BuildHelper({
	.id = Client::Id(),
	.parentId = Exsinus::Id(),
	.title = &tr::lng_settings_exsinus_client,
	.icon = &st::menuIconFave,
}, [](SectionBuilder &builder) {
	builder.addSkip();
	builder.addSubsectionTitle({
		.title = rpl::single(u"Внешний вид"_q),
	});
	builder.addSectionButton({
		.title = tr::lng_settings_exsinus_shapes(),
		.targetSection = Shapes::Id(),
		.icon = { &st::menuIconFave },
		.keywords = { u"avatar"_q, u"аватар"_q, u"рамка"_q },
	});
});

const auto kShapesMeta = BuildHelper({
	.id = Shapes::Id(),
	.parentId = Client::Id(),
	.title = &tr::lng_settings_exsinus_shapes,
	.icon = &st::menuIconFave,
}, [](SectionBuilder &builder) {
	auto picker = std::make_shared<QPointer<Picker>>();
	builder.addSkip();
	builder.add([=](const WidgetContext &ctx) {
		auto widget = object_ptr<Picker>(
			ctx.container,
			ctx.controller->session().user());
		*picker = widget.data();
		return SectionBuilder::WidgetToAdd{ .widget = std::move(widget) };
	});
	const auto action = [&](
			QString title,
			Fn<void(not_null<UserData*>)> callback) {
		builder.add([=](const WidgetContext &ctx) {
			const auto self = ctx.controller->session().user();
			auto button = CreateButtonWithIcon(
				ctx.container,
				rpl::single(title),
				st::settingsButton,
				{ &st::menuIconFave });
			button->setClickedCallback([=] {
				callback(self);
				if (const auto raw = picker->data()) {
					raw->update();
				}
			});
			return SectionBuilder::WidgetToAdd{ .widget = std::move(button) };
		});
	};
	action(u"Сменить рамку"_q, [](auto self) {
		const auto look = ::Exsinus::LookOf(self);
		Apply(self, { look.shape, (look.frame + 1) % (::Exsinus::kBlackHoleFrame + 1) });
	});
	action(u"Рамка «Чёрная дыра»"_q, [](auto self) {
		Apply(self, {
			::Exsinus::LookOf(self).shape,
			::Exsinus::kBlackHoleFrame });
	});
	action(u"Сбросить на круг без рамки"_q, [](auto self) {
		Apply(self, {});
	});
	action(u"Показать всем (через бота)"_q, [](auto) {
		::Exsinus::Publish();
	});
});

Exsinus::Exsinus(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

rpl::producer<QString> Exsinus::title() {
	return tr::lng_settings_exsinus();
}

Client::Client(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kClientMeta.build);
	Ui::ResizeFitChild(this, content);
}

rpl::producer<QString> Client::title() {
	return tr::lng_settings_exsinus_client();
}

Shapes::Shapes(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kShapesMeta.build);
	Ui::ResizeFitChild(this, content);
}

rpl::producer<QString> Shapes::title() {
	return tr::lng_settings_exsinus_shapes();
}

} // namespace

Type ExsinusId() {
	return Exsinus::Id();
}

} // namespace Settings
