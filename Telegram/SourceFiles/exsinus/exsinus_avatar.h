#pragma once

#include "exsinus/exsinus_paths.h"

#include <QtGui/QImage>

class PeerData;
class QPainter;

namespace Ui {
struct PeerUserpicView;
} // namespace Ui

namespace Exsinus {

struct Look {
	int shape = 0;
	int frame = 0;

	[[nodiscard]] bool custom() const {
		return shape || frame;
	}
	[[nodiscard]] bool redrawn() const { // нужна своя картинка вместо круга
		return shape || frame == kBlackHoleFrame;
	}
};

[[nodiscard]] Look LookOf(const PeerData *peer);
void SaveLook(Look look);
void Publish();

[[nodiscard]] QImage Masked(QImage square, int shape);
[[nodiscard]] QImage Userpic(
	const PeerData *peer,
	Ui::PeerUserpicView &view,
	int size,
	Look look);
void Animate(QPainter &p, const QRectF &rect);
void PaintFrame(QPainter &p, const QRectF &rect, Look look);

} // namespace Exsinus
