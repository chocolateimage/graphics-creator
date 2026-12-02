#include "path_element_editor.hpp"
#include "gui/gui.hpp"
#include "gui/image_viewer.hpp"
#include <QApplication>
#include <QMenu>
#include <QPalette>
#include <QWidget>

PathElementEditor::PathElementEditor(NewMainWindow *mainWindow, Scene *scene,
                                     PathElement *pathElement,
                                     ImageViewer *parent)
    : Editor(mainWindow, scene, parent), pathElement(pathElement) {
    QPixmap pix(mainWindow->dataPath + "/assets/pen-cursor-closed.png");
    pix.setDevicePixelRatio(3);
    closedCursor = QCursor(pix, 4, 4);
}

QPoint PathElementEditor::offset() {
    FrameInfo frameInfo{scene->currentFrame};
    return pathElement->getBoundingBox(frameInfo).topLeft() -
           pathElement->getRawBoundingBox(frameInfo).topLeft() +
           QPoint(pathElement->x.get(frameInfo), pathElement->y.get(frameInfo));
}

void PathElementEditor::passKeyEvent(QKeyEvent *keyEvent) {
    FrameInfo frameInfo{scene->currentFrame};
    if (keyEvent->matches(QKeySequence::Delete)) {
        Path path = pathElement->path.get(frameInfo);
        std::sort(selectedPathPoints.begin(), selectedPathPoints.end(),
                  [](int a, int b) { return a > b; });
        for (auto pointIndex : selectedPathPoints) {
            if (hoveringControlPointIndex == pointIndex) {
                hoveringControlPointIndex = -1;
            }
            if (hoveringPointIndex == pointIndex) {
                hoveringPointIndex = -1;
            }
            path.points.removeAt(pointIndex);
        }
        selectedPathPoints.clear();
        pathElement->path.set(path, frameInfo);
        repaintParent();
    } else if (keyEvent->matches(QKeySequence::SelectAll)) {
        Path path = pathElement->path.get(frameInfo);
        selectedPathPoints.clear();
        for (int i = 0; i < path.points.length(); i++) {
            selectedPathPoints.append(i);
        }
        repaintParent();
    }
}

void PathElementEditor::paint(QPainter &painter) {
    QPalette palette = imageViewer->palette();

    FrameInfo frameInfo{scene->currentFrame};
    Path path = pathElement->path.get(frameInfo);
    for (auto pointIndex : selectedPathPoints) {
        if (pointIndex >= path.points.length()) {
            selectedPathPoints.clear();
            break;
        }
    }

    painter.setRenderHint(QPainter::RenderHint::Antialiasing, true);

    QPoint offset = this->offset();
    int offsetX = offset.x();
    int offsetY = offset.y();

    for (int i = 0; i < path.points.length(); i++) {
        auto &point = path.points[i];

        if (selectedPathPoints.contains(i)) {
            painter.setPen(Qt::NoBrush);
            painter.setBrush(palette.accent());
        } else {
            painter.setPen(QPen(QColor(128, 128, 128, 200), 2.));
            painter.setBrush(Qt::NoBrush);
        }

        QPointF actualPoint = imageViewer->pixelToViewport(
            QPointF(point.x + offsetX, point.y + offsetY));
        painter.drawRect(actualPoint.x() - 4., actualPoint.y() - 4., 8., 8.);
    }

    painter.setBrush(Qt::NoBrush);
    for (auto pointIndex : selectedPathPoints) {
        auto &point = path.points[pointIndex];
        if (point.controlX1 == 0 && point.controlY1 == 0 &&
            point.controlX2 == 0 && point.controlY2 == 0)
            continue;

        QPoint fromPoint =
            imageViewer
                ->pixelToViewport(QPointF(point.x + point.controlX2 + offsetX,
                                          point.y + point.controlY2 + offsetY))
                .toPoint();
        QPoint pointPoint =
            imageViewer
                ->pixelToViewport(QPointF(point.x + offsetX, point.y + offsetY))
                .toPoint();
        QPoint toPoint =
            imageViewer
                ->pixelToViewport(QPointF(point.x + point.controlX1 + offsetX,
                                          point.y + point.controlY1 + offsetY))
                .toPoint();

        painter.setPen(QPen(palette.accent(), 2));
        painter.drawLine(fromPoint, pointPoint);
        painter.drawLine(toPoint, pointPoint);

        painter.setPen(QPen(palette.accent(), 2));
        painter.setBrush(palette.base());
        painter.drawEllipse(fromPoint, 4, 4);
        painter.drawEllipse(toPoint, 4, 4);
    }
}

bool PathElementEditor::mousePressEvent(const QPoint &pixelPosition,
                                        QMouseEvent *event) {
    FrameInfo frameInfo{scene->currentFrame};
    QPoint offset = this->offset();
    QPoint pos = pixelPosition - offset;
    if (event->button() == Qt::MouseButton::LeftButton) {
        Path path = pathElement->path.get(frameInfo);

        Qt::KeyboardModifiers keyboardModifiers =
            QApplication::keyboardModifiers();

        if (hoveringControlPointIndex != -1) {
            selectedPathPoints.clear();
            selectedPathPoints.append(hoveringControlPointIndex);
            PathPoint &point = path.points[hoveringControlPointIndex];
            bool isSymmetric = point.controlX1 == -point.controlX2 &&
                               point.controlY1 == -point.controlY2;
            if (keyboardModifiers.testFlag(Qt::AltModifier) || !isSymmetric) {
                currentHold = hoveringControlPointIsFrom
                                  ? HoldType::ControlPointFrom
                                  : HoldType::ControlPointTo;
            } else {
                currentHold = hoveringControlPointIsFrom
                                  ? HoldType::ControlPointBothFrom
                                  : HoldType::ControlPointBothTo;
            }

            beginHold(pos);

            repaintParent();
            return true;
        }

        if (hoveringPointIndex != -1) {
            PathPoint &point = path.points[hoveringPointIndex];

            if (isClosingPath) {
                path.closed = true;
                pathElement->path.set(path, frameInfo);
                emit closeEditor();
                return true;
            }

            if (keyboardModifiers.testFlag(Qt::ShiftModifier)) {
                if (selectedPathPoints.contains(hoveringPointIndex)) {
                    selectedPathPoints.removeOne(hoveringPointIndex);
                } else {
                    selectedPathPoints.append(hoveringPointIndex);
                }
            } else {
                if (!selectedPathPoints.contains(hoveringPointIndex)) {
                    selectedPathPoints.clear();
                    selectedPathPoints.append(hoveringPointIndex);
                }
            }

            bool hasNoControlPoints =
                point.controlX1 == 0 && point.controlX2 == 0 &&
                point.controlY1 == 0 && point.controlY2 == 0;

            if (keyboardModifiers.testFlag(Qt::AltModifier) &&
                hasNoControlPoints) {
                currentHold = HoldType::ControlPointBothTo;
            } else {
                currentHold = HoldType::Move;
            }

            beginHold(pos);

            repaintParent();
            return true;
        }

        int insertIndex = path.points.length();
        if (!selectedPathPoints.isEmpty()) {
            insertIndex = selectedPathPoints.first() + 1;
        }

        path.points.insert(insertIndex, PathPoint{pos.x(), pos.y()});
        selectedPathPoints.clear();
        selectedPathPoints.append(insertIndex);
        pathElement->path.set(path, frameInfo);

        currentHold = HoldType::ControlPointBothTo;
        beginHold(pos);
        return true;
    } else if (event->button() == Qt::MouseButton::RightButton) {
        int pointIndex = hoveringPointIndex;
        if (pointIndex == -1) {
            pointIndex = hoveringControlPointIndex;
        }
        if (pointIndex != -1) {
            Path path = pathElement->path.get(frameInfo);
            selectedPathPoints.clear();
            selectedPathPoints.append(pointIndex);
            repaintParent();

            PathPoint &point = path.points[pointIndex];

            QMenu menu;

            bool isSymmetric = point.controlX1 == -point.controlX2 &&
                               point.controlY1 == -point.controlY2;
            bool hasNoControlPoints =
                point.controlX1 == 0 && point.controlX2 == 0 &&
                point.controlY1 == 0 && point.controlY2 == 0;

            QAction *makeSymmetric = nullptr;
            QAction *removeControlPoints = nullptr;
            if (!isSymmetric) {
                makeSymmetric = menu.addAction(
                    QIcon::fromTheme("node-type-symmetric"), "Make symmetric");
            }
            if (!hasNoControlPoints) {
                removeControlPoints =
                    menu.addAction(QIcon::fromTheme("format-node-corner"),
                                   "Remove control points");
            }

            if (!menu.actions().isEmpty()) {
                menu.addSeparator();
            }

            QAction *removeAction =
                menu.addAction(QIcon::fromTheme("delete"), "Remove point");
            removeAction->setShortcut(QKeySequence("Delete"));

            QAction *triggered = menu.exec(QCursor::pos());
            if (triggered == removeAction) {
                path.points.removeAt(pointIndex);
                selectedPathPoints.clear();
                pathElement->path.set(path, frameInfo);
                repaintParent();
            } else if (triggered == makeSymmetric) {
                point.controlX2 = -point.controlX1;
                point.controlY2 = -point.controlY1;
                pathElement->path.set(path, frameInfo);
                repaintParent();
            } else if (triggered == removeControlPoints) {
                point.controlX1 = 0;
                point.controlY1 = 0;
                point.controlX2 = 0;
                point.controlY2 = 0;
                pathElement->path.set(path, frameInfo);
                repaintParent();
            }
        } else {
            emit closeEditor();
        }
        return true;
    }

    return false;
}

void PathElementEditor::beginHold(const QPoint &pos) {
    FrameInfo frameInfo{scene->currentFrame};
    Path path = pathElement->path.get(frameInfo);

    startHoldCursorPosition = pos;
    startHoldPositions.clear();

    switch (currentHold) {
    case HoldType::Move: {
        for (int pointIndex : selectedPathPoints) {
            const auto &point = path.points[pointIndex];
            startHoldPositions.append(QPoint(point.x, point.y));
        }
        break;
    }
    case HoldType::ControlPointFrom: {
        for (int pointIndex : selectedPathPoints) {
            const auto &point = path.points[pointIndex];
            startHoldPositions.append(QPoint(point.controlX2, point.controlY2));
        }
        break;
    }
    case HoldType::ControlPointBothFrom:
    case HoldType::ControlPointBothTo:
    case HoldType::ControlPointTo: {
        for (int pointIndex : selectedPathPoints) {
            const auto &point = path.points[pointIndex];
            startHoldPositions.append(QPoint(point.controlX1, point.controlY1));
        }
        break;
    }
    }
}

bool PathElementEditor::mouseMoveEvent(const QPoint &pixelPosition,
                                       QMouseEvent *event) {
    FrameInfo frameInfo{scene->currentFrame};
    QPoint offset = this->offset();
    QPoint pos = pixelPosition - offset;
    QPoint viewportPos = event->position().toPoint();

    Path path = pathElement->path.get(frameInfo);

    setStatusTip(
        QStringLiteral("Click to create a point. Click and drag to move "
                       "control points out. Right click to finish editing."));

    if (event->buttons().testFlag(Qt::MouseButton::LeftButton)) {
        setStatusTip(
            QStringLiteral("Hold shift to move in a single direction"));

        int index = 0;

        QPoint moved = pos - startHoldCursorPosition;
        if (QApplication::keyboardModifiers().testFlag(Qt::ShiftModifier)) {
            if (qAbs(moved.x()) > qAbs(moved.y())) {
                moved = {moved.x(), 0};
            } else {
                moved = {0, moved.y()};
            }
        }

        for (auto pointIndex : selectedPathPoints) {
            QPoint &startPosition = startHoldPositions[index];
            PathPoint &point = path.points[pointIndex];

            if (currentHold == HoldType::Move) {
                point.x = startPosition.x() + moved.x();
                point.y = startPosition.y() + moved.y();
            } else if (currentHold == HoldType::ControlPointFrom) {
                point.controlX2 = startPosition.x() + moved.x();
                point.controlY2 = startPosition.y() + moved.y();
            } else if (currentHold == HoldType::ControlPointTo) {
                point.controlX1 = startPosition.x() + moved.x();
                point.controlY1 = startPosition.y() + moved.y();
            } else if (currentHold == HoldType::ControlPointBothFrom) {
                point.controlX1 = startPosition.x() - moved.x();
                point.controlY1 = startPosition.y() - moved.y();
                point.controlX2 = -point.controlX1;
                point.controlY2 = -point.controlY1;
            } else if (currentHold == HoldType::ControlPointBothTo) {
                point.controlX1 = startPosition.x() + moved.x();
                point.controlY1 = startPosition.y() + moved.y();
                point.controlX2 = -point.controlX1;
                point.controlY2 = -point.controlY1;
            }

            index++;
        }
        pathElement->path.set(path, frameInfo);
        return true;
    }

    hoveringPointIndex = -1;
    hoveringControlPointIndex = -1;
    isClosingPath = false;

    int index = -1;
    for (const auto &point : path.points) {
        index++;

        if ((imageViewer->pixelToViewport(QPoint(point.x, point.y) + offset) -
             viewportPos)
                .manhattanLength() < 12) {

            hoveringPointIndex = index;
            break;
        }

        if (point.controlX1 == 0 && point.controlY1 == 0 &&
            point.controlX2 == 0 && point.controlY2 == 0) {
            continue;
        }

        if (!selectedPathPoints.contains(index))
            continue;

        QPoint fromPoint =
            imageViewer
                ->pixelToViewport(QPointF(point.x + point.controlX2,
                                          point.y + point.controlY2) +
                                  offset)
                .toPoint();
        QPoint toPoint =
            imageViewer
                ->pixelToViewport(QPointF(point.x + point.controlX1,
                                          point.y + point.controlY1) +
                                  offset)
                .toPoint();
        bool hoveringFromPoint =
            (fromPoint - viewportPos).manhattanLength() < 12;
        bool hoveringToPoint = (toPoint - viewportPos).manhattanLength() < 12;

        if (hoveringFromPoint || hoveringToPoint) {
            hoveringControlPointIndex = index;
            hoveringControlPointIsFrom = hoveringFromPoint;
            break;
        }
    }

    if (hoveringPointIndex != -1) {
        if (!path.closed && selectedPathPoints.length() == 1 &&
            path.points.length() > 1) {
            if ((selectedPathPoints[0] == 0 &&
                 hoveringPointIndex == path.points.length() - 1) ||
                (selectedPathPoints[0] == path.points.length() - 1 &&
                 hoveringPointIndex == 0)) {
                isClosingPath = true;
            }
        }
    }

    if (hoveringControlPointIndex != -1) {
        const auto &point = path.points[hoveringControlPointIndex];
        bool isSymmetric = point.controlX1 == -point.controlX2 &&
                           point.controlY1 == -point.controlY2;
        if (isSymmetric) {
            setStatusTip(QStringLiteral(
                "Drag to move control points. Hold alt to only move "
                "hovering control point."));
        } else {
            setStatusTip(QStringLiteral(
                "Drag to move control point. Right click to make "
                "control points symmetric."));
        }
    } else if (isClosingPath) {
        setStatusTip("Click to close path");
    } else if (hoveringPointIndex != -1) {
        const auto &point = path.points[hoveringPointIndex];
        if (point.controlX1 != 0 || point.controlX2 != 0 ||
            point.controlY1 != 0 || point.controlY2 != 0) {
            setStatusTip(QStringLiteral(
                "Drag to move point. Right click for more options."));
        } else {
            setStatusTip(QStringLiteral(
                "Drag to move point. Hold alt to drag out control "
                "points instead. Right click for more options."));
        }
    }

    if (hoveringPointIndex != -1 || hoveringControlPointIndex != -1) {
        if (isClosingPath) {
            cursor = closedCursor;
        } else {
            cursor = Qt::ArrowCursor;
        }
    } else {
        cursor = Qt::BlankCursor;
    }
    emit cursorChanged();

    return false;
}

bool PathElementEditor::mouseReleaseEvent(const QPoint &pixelPosition,
                                          QMouseEvent *event) {
    return false;
}

PathElementEditor::~PathElementEditor() {}
