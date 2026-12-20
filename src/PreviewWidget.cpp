/*
 *  HDRMerge - HDR exposure merging software.
 *  Copyright 2012 Javier Celaya
 *  jcelaya@gmail.com
 *
 *  This file is part of HDRMerge.
 *
 *  HDRMerge is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  HDRMerge is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with HDRMerge. If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "PreviewWidget.hpp"
#include <QImage>
#include <QPainter>
#include <QFuture>
#include <QtConcurrent/QtConcurrent>
#include <QApplication>
#include <QBitmap>
#include <QAction>
#include <cmath>
#include "Log.hpp"
using namespace hdrmerge;


PreviewWidget::PreviewWidget(ImageStack & s, QWidget * parent) : QWidget(parent), stack(s),
width(0), height(0), flip(0), addPixels(false), rmPixels(false), layer(0), radius(5),
mouseX(0), mouseY(0), lastPaintX(0), lastPaintY(0), expMult(1.0), cancelRender(false), zoom(1.0), scaledPixmapZoom(0.0) {
    float g = 1.0f / 2.2f;
    for (int i = 0; i < 65536; i++) {
        gamma[i] = (int)std::floor(65536.0f * std::pow(i / 65536.0f, g)) >> 8;
    }
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    setMouseTracking(true);
}


void PreviewWidget::reload() {
    layer = 0;
    expMult = 1.0;
    flip = stack.size() ? stack.getFlip() : 0;
    if (flip == 5 || flip == 6) {
        width = stack.getHeight();
        height = stack.getWidth();
    } else {
        width = stack.getWidth();
        height = stack.getHeight();
    }
    pixmap.reset();
    scaledPixmap = QPixmap();
    scaledPixmapZoom = 0.0;
    resize(QSize(0, 0));
    repaintAsync();
}


void PreviewWidget::repaintAsync() {
    cancelRender = true;
    currentRender.waitForFinished();
    currentRender = QtConcurrent::run(this, &PreviewWidget::render, QRect(0, 0, width, height));
}


void PreviewWidget::rotate(int & x, int & y) const {
    int tmp;
    switch (flip) {
        case 3:
            x = width - 1 - x;
            y = height - 1 - y;
            break;
        case 5:
            tmp = x;
            x = height - 1 - y;
            y = tmp;
            break;
        case 6:
            tmp = x;
            x = y;
            y = width - 1 - tmp;
            break;
    }
}


QSize PreviewWidget::sizeHint() const {
    return pixmap.get() ? scaledSize() : QSize(0, 0);
}


QSize PreviewWidget::scaledSize() const {
    return QSize(std::max(1, (int)std::lround(width * zoom)), std::max(1, (int)std::lround(height * zoom)));
}


// Converts a rectangle in preview image coordinates to widget coordinates,
// rounding outwards so that every touched widget pixel is included.
QRect PreviewWidget::toWidget(QRect imageRect) const {
    int left = (int)std::floor(imageRect.left() * zoom);
    int top = (int)std::floor(imageRect.top() * zoom);
    int right = (int)std::ceil((imageRect.right() + 1) * zoom);
    int bottom = (int)std::ceil((imageRect.bottom() + 1) * zoom);
    return QRect(left, top, right - left, bottom - top);
}


void PreviewWidget::setZoom(double z) {
    if (z <= 0.0 || z == zoom) return;
    zoom = z;
    if (pixmap.get()) {
        resize(scaledSize());
    }
    if (addPixels || rmPixels) {
        createBrush(addPixels);
    }
    update();
}


void PreviewWidget::paintEvent(QPaintEvent * event) {
    if (!pixmap.get()) return;
    QPainter painter(this);
    QRect target = event->rect();
    if (zoom == 1.0) {
        painter.drawPixmap(target, *pixmap, target);
    } else if (zoom < 1.0) {
        // Scaling the full image on every repaint is too slow for large raws,
        // so a smoothly downscaled copy is kept for the current zoom.
        if (scaledPixmapZoom != zoom) {
            scaledPixmap = pixmap->scaled(scaledSize(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            scaledPixmapZoom = zoom;
        }
        painter.drawPixmap(target, scaledPixmap, target);
    } else {
        // Zoomed in: draw only the visible source pixels, without smoothing,
        // so that individual pixels can be inspected.
        QRectF source(target.left() / zoom, target.top() / zoom, target.width() / zoom, target.height() / zoom);
        painter.drawPixmap(QRectF(target), *pixmap, source);
    }
    if ((addPixels || rmPixels) && underMouse()) {
        int r = brush.width() / 2;
        painter.drawPixmap(mouseX - r, mouseY - r, brush);
    }
}


QRgb PreviewWidget::getColor(int layer, int v) {
    int v70 = v*7/10;
    switch (layer % 7) {
        case 0:
            return qRgb(v70, v, v70); break;
        case 1:
            return qRgb(v70, v70, v); break;
        case 2:
            return qRgb(v, v70, v70); break;
        case 3:
            return qRgb(v, v, v70); break;
        case 4:
            return qRgb(v, v70, v); break;
        case 5:
            return qRgb(v70, v, v); break;
        default:
            return qRgb(v, v, v); break;
    }
}


QRgb PreviewWidget::rgb(int col, int row) const {
    rotate(col, row);
    int v = (int)stack.value(col, row) * expMult;
    if (v < 0) v = 0;
    else if (v > 65535) v = 65535;
    return getColor(stack.getImageAt(col, row), gamma[v]);
}


void PreviewWidget::render(QRect zone) {
    if (!stack.size()) return;
    zone = zone.intersected(QRect(0, 0, width, height));
    if (zone.isNull()) return;
    cancelRender = false;
    QImage image(zone.width(), zone.height(), QImage::Format_RGB32);
    #pragma omp parallel for schedule(dynamic)
    for (int row = zone.top(); row <= zone.bottom(); row++) {
        QRgb * scanLine = reinterpret_cast<QRgb *>(image.scanLine(row - zone.top()));
        for (int col = zone.left(); !cancelRender && col <= zone.right(); col++) {
            *scanLine++ = rgb(col, row);
        }
    }
    if (!cancelRender) {
        QMetaObject::invokeMethod(this, "paintImage", Qt::AutoConnection,
                                Q_ARG(QPoint, zone.topLeft()), Q_ARG(const QImage &, image));
    }
}


void PreviewWidget::paintImage(QPoint where, const QImage & image) {
    bool first = !pixmap.get();
    if (first) {
        pixmap.reset(new QPixmap);
        *pixmap = QPixmap::fromImage(image);
        scaledPixmapZoom = 0.0;
        resize(scaledSize());
    } else {
        QPainter painter(pixmap.get());
        painter.drawImage(where, image);
        if (scaledPixmapZoom != 0.0) {
            if (image.size() == pixmap->size()) {
                // Full re-render (e.g. brightness change): rebuild the scaled copy on the next repaint.
                scaledPixmapZoom = 0.0;
            } else {
                // Local edit: update only the affected part of the scaled copy.
                QRect src = toWidget(QRect(where, image.size())).adjusted(-1, -1, 1, 1);
                QRect imageArea = QRect(std::floor(src.left() / zoom), std::floor(src.top() / zoom),
                                        std::ceil(src.width() / zoom) + 1, std::ceil(src.height() / zoom) + 1)
                                  .intersected(pixmap->rect());
                QPainter scaledPainter(&scaledPixmap);
                scaledPainter.setRenderHint(QPainter::SmoothPixmapTransform);
                scaledPainter.setClipRect(src);
                scaledPainter.drawPixmap(QRectF(imageArea.left() * zoom, imageArea.top() * zoom,
                                                imageArea.width() * zoom, imageArea.height() * zoom),
                                         *pixmap, QRectF(imageArea));
            }
        }
    }
    update(toWidget(QRect(where, image.size())).adjusted(-1, -1, 1, 1));
    if (first) {
        emit imageReady();
    }
}


void PreviewWidget::createBrush(bool plus) {
    // The brush outline shows the painted area at the current zoom.
    int radius = std::max(1, (int)std::lround(this->radius * zoom));
    brush = QPixmap(radius*2 + 1, radius*2 + 1);
    brush.fill(Qt::white);
    {
        QPainter painter(&brush);
        painter.setPen(QPen(QColor(64, 64, 64), 2, Qt::SolidLine));
        painter.drawEllipse(0, 0, radius*2, radius*2);
        QPen dashed(QColor(128, 128, 128), 2, Qt::CustomDashLine);
        dashed.setDashPattern(QVector<qreal>({3, 4}));
        painter.setPen(dashed);
        painter.drawEllipse(0, 0, radius*2, radius*2);
        painter.drawLine(radius - 2, radius, radius + 2, radius);
        if (plus)
            painter.drawLine(radius, radius - 2, radius, radius + 2);
    }
    brush.setMask(brush.createMaskFromColor(Qt::white));
}


void PreviewWidget::setShowBrush() {
    if (addPixels || rmPixels) {
        createBrush(addPixels);
        setCursor(QCursor(Qt::BlankCursor));
    }
    update();
}


void PreviewWidget::mouseEvent(QMouseEvent * event, bool pressed) {
    mouseX = event->x();
    mouseY = event->y();
    // Position in preview image coordinates (before undoing the flip)
    int ix = (int)std::floor(mouseX / zoom), iy = (int)std::floor(mouseY / zoom);
    int rx = ix, ry = iy;
    rotate(rx, ry);
    if (rx >= 0 && rx < (int)stack.getWidth() && ry >= 0 && ry < (int)stack.getHeight())
        emit pixelUnderMouse(rx, ry);
    if ((event->buttons() & Qt::LeftButton) && (addPixels || rmPixels)) {
        event->accept();
        if (pressed) {
            stack.getMask().startAction(addPixels, layer);
            lastPaintX = ix;
            lastPaintY = iy;
        }
        // Mouse events can be far apart, especially when zoomed out, so paint
        // along the segment from the previous position to avoid gaps in the stroke.
        int dx = ix - lastPaintX, dy = iy - lastPaintY;
        int steps = std::max(1, (int)std::ceil(std::hypot(dx, dy) / std::max(1.0, radius / 2.0)));
        for (int i = pressed ? steps : 1; i <= steps; ++i) {
            int px = lastPaintX + dx * i / steps, py = lastPaintY + dy * i / steps;
            rotate(px, py);
            stack.getMask().editPixels(px, py, radius);
        }
        render(QRect(std::min(ix, lastPaintX) - radius, std::min(iy, lastPaintY) - radius,
                     std::abs(dx) + 2*radius + 1, std::abs(dy) + 2*radius + 1));
        lastPaintX = ix;
        lastPaintY = iy;
    } else {
        event->ignore();
    }
    update();
}


void PreviewWidget::wheelEvent(QWheelEvent * event) {
    Qt::KeyboardModifiers mods = QApplication::queryKeyboardModifiers();
    if (mods & Qt::ControlModifier) {
        event->accept();
        int delta = event->angleDelta().y();
        if (delta != 0) {
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
            QPoint pos = event->position().toPoint();
#else
            QPoint pos = event->pos();
#endif
            emit zoomRequested(delta > 0 ? 1 : -1, pos);
        }
    } else if (mods & Qt::AltModifier) {
        event->accept();
        int step = event->angleDelta().y() / 24;
        if (step == 0) step = event->angleDelta().y() > 0 ? 1 : -1;
        setRadius(radius - step);
        emit radiusChanged(radius);
    } else {
        event->ignore();
    }
}


void PreviewWidget::undo() {
    if (stack.getMask().canUndo()) {
        QRect undoRect = stack.getMask().undo();
        render(QRect(unrotate(undoRect.topLeft()), unrotate(undoRect.bottomRight())));
    }
}


void PreviewWidget::redo() {
    if (stack.getMask().canRedo()) {
        QRect redoRect = stack.getMask().redo();
        render(QRect(unrotate(redoRect.topLeft()), unrotate(redoRect.bottomRight())));
    }
}
