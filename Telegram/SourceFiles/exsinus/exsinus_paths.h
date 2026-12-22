#pragma once

#include <QtCore/QList>
#include <QtGui/QPainterPath>
#include <QtGui/QTransform>

#include <cmath>

namespace Exsinus {

constexpr auto kShapes = 8;
constexpr auto kThemeFrame = 5;
constexpr auto kBlackHoleFrame = 6;
constexpr auto kBlackHoleInset = 0.76; // доля аватарки внутри рамки

inline QPainterPath Rounded(const QList<QPointF> &v, double k) {
	auto path = QPainterPath();
	const auto n = v.size();
	for (auto i = 0; i != n; ++i) {
		const auto a = v[i] + (v[(i + n - 1) % n] - v[i]) * k;
		const auto b = v[i] + (v[(i + 1) % n] - v[i]) * k;
		if (i) {
			path.lineTo(a);
		} else {
			path.moveTo(a);
		}
		path.quadTo(v[i], b);
	}
	path.closeSubpath();
	return path;
}

template <typename Radius>
inline QPainterPath Polar(int n, Radius radius) {
	auto path = QPainterPath();
	for (auto i = 0; i != n; ++i) {
		const auto t = 2 * M_PI * i / n - M_PI / 2;
		const auto point = QPointF(std::cos(t), std::sin(t)) * radius(t, i);
		if (i) {
			path.lineTo(point);
		} else {
			path.moveTo(point);
		}
	}
	path.closeSubpath();
	return path;
}

inline QPainterPath UnitPath(int shape) {
	auto path = QPainterPath();
	const auto points = [](int n, auto radius) {
		auto result = QList<QPointF>();
		for (auto i = 0; i != n; ++i) {
			const auto t = 2 * M_PI * i / n - M_PI / 2;
			result.push_back(QPointF(std::cos(t), std::sin(t)) * radius(i));
		}
		return result;
	};
	const auto one = [](int) { return 1.; };
	switch (shape) {
	case 1: return Polar(240, [](double t, int) { // squircle
		return std::pow(
			std::pow(std::cos(t), 4) + std::pow(std::sin(t), 4),
			-0.25);
	});
	case 2: return Rounded(points(4, one), 0.22); // diamond
	case 3: return Rounded( // star
		points(10, [](int i) { return (i % 2) ? 0.6 : 1.; }),
		0.3);
	case 4: { // clover
		path.setFillRule(Qt::WindingFill);
		for (const auto x : { -420., 420. }) { // крупно: simplified() огрубляет мелкие кривые
			for (const auto y : { -420., 420. }) {
				path.addEllipse(QPointF(x, y), 560, 560);
			}
		}
		path.addRect(-420, -420, 840, 840);
		return path.simplified();
	}
	case 5: return Polar(360, [](double t, int) { // cookie
		return 0.93 + 0.07 * std::cos(12 * t);
	});
	case 6: // heart
		path.moveTo(0, 0.9);
		path.cubicTo(-0.35, 0.65, -1, 0.2, -1, -0.3);
		path.cubicTo(-1, -0.95, -0.25, -1.05, 0, -0.5);
		path.cubicTo(0.25, -1.05, 1, -0.95, 1, -0.3);
		path.cubicTo(1, 0.2, 0.35, 0.65, 0, 0.9);
		return path;
	case 7: return Rounded(points(6, one), 0.2); // hexagon
	}
	path.addEllipse(QPointF(), 1, 1);
	return path;
}

inline QPainterPath ShapePath(int shape, const QRectF &rect) {
	const auto path = UnitPath(shape);
	const auto from = path.boundingRect();
	const auto scale = std::min(
		rect.width() / from.width(),
		rect.height() / from.height());
	auto t = QTransform();
	t.translate(rect.center().x(), rect.center().y());
	t.scale(scale, scale);
	t.translate(-from.center().x(), -from.center().y());
	return t.map(path);
}

} // namespace Exsinus
