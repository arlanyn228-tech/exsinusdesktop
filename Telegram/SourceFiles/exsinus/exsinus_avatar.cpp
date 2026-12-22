#include "exsinus/exsinus_avatar.h"

#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_peer.h"
#include "data/data_user.h"
#include "ui/basic_click_handlers.h"
#include "ui/userpic_view.h"
#include "window/window_controller.h"
#include "mainwindow.h"

#include "styles/palette.h"

#include <QtCore/QCache>
#include <QtCore/QDateTime>
#include <QtCore/QPointer>
#include <QtCore/QHash>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QTimer>
#include <QtGui/QConicalGradient>
#include <QtGui/QPainter>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

namespace Exsinus {
namespace {

// Заполнить перед сборкой.
const auto kServer = u""_q; // https://exsinus.ВАШ.workers.dev
const auto kBot = u""_q; // username бота без @

auto Others = QHash<quint64, Look>();

[[nodiscard]] Look Checked(int shape, int frame) {
	return {
		(shape >= 0 && shape < kShapes) ? shape : 0,
		(frame >= 0 && frame <= kBlackHoleFrame) ? frame : 0,
	};
}

void Fetch(QNetworkAccessManager *network) {
	const auto reply = network->get(QNetworkRequest(QUrl(kServer)));
	QObject::connect(reply, &QNetworkReply::finished, network, [=] {
		reply->deleteLater();
		if (reply->error() != QNetworkReply::NoError) {
			return;
		}
		const auto all = QJsonDocument::fromJson(reply->readAll()).object();
		Others.clear();
		for (auto i = all.begin(); i != all.end(); ++i) {
			const auto v = i.value().toArray();
			Others.insert(
				i.key().toULongLong(),
				Checked(v.at(0).toInt(), v.at(1).toInt()));
		}
		if (const auto window = Core::App().activeWindow()) {
			window->widget()->update();
		}
	});
}

void StartSync() {
	static auto started = false;
	if (started || kServer.isEmpty()) {
		return;
	}
	started = true;
	const auto network = new QNetworkAccessManager(qApp);
	const auto timer = new QTimer(network);
	QObject::connect(timer, &QTimer::timeout, network, [=] {
		Fetch(network);
	});
	timer->start(10 * 60 * 1000);
	Fetch(network);
}

[[nodiscard]] Look Mine() {
	const auto &settings = Core::App().settings();
	return Checked(
		settings.readPref<int>("exsinus-shape", 0),
		settings.readPref<int>("exsinus-frame", 0));
}

void PaintBlackHole(QPainter &p, const QRectF &rect, int shape) {
	const auto size = rect.width();
	const auto accent = st::windowActiveTextFg->c; // цвет темы
	const auto deep = accent.darker(450);
	const auto light = accent.lighter(170);
	const auto faded = [](QColor color, int alpha) {
		color.setAlpha(alpha);
		return color;
	};
	const auto ring = [&](double scale) {
		auto r = QRectF(QPointF(), rect.size() * scale);
		r.moveCenter(rect.center());
		return ShapePath(shape, r);
	};
	auto outside = QPainterPath();
	outside.addRect(rect);
	outside.addPath(ring(kBlackHoleInset)); // OddEven: дыра под аватарку
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setClipPath(outside, Qt::IntersectClip);
	p.setBrush(Qt::NoBrush);
	const auto stroke = [&](const QBrush &brush, double width, double scale) {
		p.setPen(QPen(brush, size * width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		p.drawPath(ring(scale));
	};
	for (auto i = 0; i != 3; ++i) { // аура
		stroke(faded(accent, 55 - i * 15), 0.08 + i * 0.03, 0.86);
	}
	const auto time = QDateTime::currentMSecsSinceEpoch();
	auto disk = QConicalGradient(rect.center(), -360. * (time % 4000) / 4000);
	disk.setColorAt(0.00, deep);
	disk.setColorAt(0.40, accent);
	disk.setColorAt(0.70, light);
	disk.setColorAt(0.78, accent);
	disk.setColorAt(1.00, deep);
	stroke(disk, 0.085, 0.87);
	auto glint = QConicalGradient(rect.center(), -360. * (time % 2300) / 2300);
	glint.setColorAt(0.00, faded(light, 0));
	glint.setColorAt(0.12, faded(light, 200));
	glint.setColorAt(0.20, faded(light, 0));
	glint.setColorAt(1.00, faded(light, 0));
	stroke(glint, 0.02, 0.89);
	stroke(accent.darker(900), 0.06, 0.79); // горизонт событий
	p.restore();
}

} // namespace

// Перерисовывает только те участки, где сейчас видна анимированная рамка.
void Animate(QPainter &p, const QRectF &rect) {
	const auto device = p.device();
	if (device->devType() != QInternal::Widget) {
		return;
	}
	static auto dirty = QList<std::pair<QPointer<QWidget>, QRect>>();
	static const auto timer = [] {
		const auto result = new QTimer(qApp);
		QObject::connect(result, &QTimer::timeout, result, [=] {
			if (dirty.isEmpty()) {
				result->stop();
			}
			for (const auto &[widget, area] : std::exchange(dirty, {})) {
				if (widget) {
					widget->update(area);
				}
			}
		});
		return result;
	}();
	dirty.push_back({
		static_cast<QWidget*>(device),
		p.combinedTransform().mapRect(rect).toAlignedRect(),
	});
	if (!timer->isActive()) {
		timer->start(33);
	}
}

Look LookOf(const PeerData *peer) {
	const auto user = peer ? peer->asUser() : nullptr;
	if (!user) {
		return {};
	}
	StartSync();
	return user->isSelf()
		? Mine()
		: Others.value(peerToUser(user->id).bare);
}

void SaveLook(Look look) {
	Core::App().settings().writePref<int>("exsinus-shape", look.shape);
	Core::App().settings().writePref<int>("exsinus-frame", look.frame);
	Core::App().saveSettingsDelayed();
}

void Publish() {
	if (!kBot.isEmpty()) {
		const auto look = Mine();
		UrlClickHandler::Open(u"https://t.me/%1?start=s%2_%3"_q
			.arg(kBot)
			.arg(look.shape)
			.arg(look.frame));
	}
}

QImage Masked(QImage square, int shape) {
	const auto ratio = square.devicePixelRatio();
	square.setDevicePixelRatio(1.);
	auto mask = QImage(square.size(), QImage::Format_ARGB32_Premultiplied);
	mask.fill(Qt::transparent);
	{
		auto p = QPainter(&mask);
		p.setRenderHint(QPainter::Antialiasing);
		p.fillPath(ShapePath(shape, QRectF(mask.rect())), Qt::white);
	}
	auto result = square.convertToFormat(QImage::Format_ARGB32_Premultiplied);
	{
		auto p = QPainter(&result);
		p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
		p.drawImage(0, 0, mask);
	}
	result.setDevicePixelRatio(ratio);
	return result;
}

QImage Userpic(
		const PeerData *peer,
		Ui::PeerUserpicView &view,
		int size,
		Look look) {
	static auto cache = QCache<QString, QImage>(300);
	const auto unique = peer->userpicUniqueKey(view);
	const auto key = u"%1:%2:%3:%4"_q
		.arg(unique.first)
		.arg(unique.second)
		.arg(size)
		.arg(look.shape * 8 + (look.frame == kBlackHoleFrame));
	if (const auto found = cache.object(key)) {
		return *found;
	}
	auto result = Masked(PeerData::GenerateUserpicImage(
		const_cast<PeerData*>(peer),
		view,
		size,
		0), look.shape);
	if (look.frame == kBlackHoleFrame) {
		const auto inner = int(size * kBlackHoleInset);
		auto full = QImage(size, size, QImage::Format_ARGB32_Premultiplied);
		full.fill(Qt::transparent);
		{
			auto p = QPainter(&full);
			p.setRenderHint(QPainter::SmoothPixmapTransform);
			p.drawImage(
				QRect((size - inner) / 2, (size - inner) / 2, inner, inner),
				result);
		}
		result = std::move(full);
	}
	cache.insert(key, new QImage(result));
	return result;
}

void PaintFrame(QPainter &p, const QRectF &rect, Look look) {
	if (!look.frame) {
		return;
	} else if (look.frame == kBlackHoleFrame) {
		PaintBlackHole(p, rect, look.shape);
		Animate(p, rect);
		return;
	}
	static const QColor kColors[4][3] = {
		{ 0x00f5ff, 0x8a2bff, 0xff2bd6 }, // neon
		{ 0xfff1a8, 0xd4a017, 0x8a5a00 }, // gold
		{ 0xff3b3b, 0x3bff6f, 0x3b7bff }, // rainbow
		{ 0x12002e, 0x6a3cff, 0xffffff }, // space
	};
	const auto accent = st::windowBgActive->c; // цвет темы
	const QColor theme[3] = { accent, accent.lighter(150), accent.darker(130) };
	const auto &c = (look.frame == kThemeFrame)
		? theme
		: kColors[look.frame - 1];
	auto gradient = QConicalGradient(rect.center(), 90);
	for (auto i = 0; i != 7; ++i) {
		gradient.setColorAt(i / 6., c[i % 3]);
	}
	const auto width = std::max(rect.width() / 14., 1.5);
	const auto half = width / 2;
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(
		QBrush(gradient),
		width,
		Qt::SolidLine,
		Qt::RoundCap,
		Qt::RoundJoin));
	p.drawPath(ShapePath(
		look.shape,
		rect.adjusted(half, half, -half, -half)));
	p.restore();
}

} // namespace Exsinus
