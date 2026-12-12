#include "text_element_editor.hpp"
#include "gui/draggable_spinbox.hpp"
#include "gui/gui.hpp"
#include "gui/image_viewer.hpp"
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QFormLayout>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QString>
#include <QTextBoundaryFinder>
#include <QWidget>
#include <fontconfig/fontconfig.h>

TextElementEditor::TextElementEditor(NewMainWindow *mainWindow, Scene *scene,
                                     TextElement *textElement,
                                     ImageViewer *parent)
    : Editor(mainWindow, scene, parent), textElement(textElement) {
    tempSpan = textElement->createDefaultTextSpan();
    selectionLength =
        textElement->text.get({scene->currentFrame}).spans.length();
    dockContentWidget = new QWidget();
    QFormLayout *layout = new QFormLayout(dockContentWidget);

    fontComboBox = new FontComboBox(dockContentWidget);
    fontComboBox->setSizePolicy(QSizePolicy::Policy::Expanding,
                                QSizePolicy::Policy::Fixed);
    connect(fontComboBox, &FontComboBox::currentTextChanged, this,
            &TextElementEditor::setFont);
    layout->addRow("Font", fontComboBox);

    fontSize = new DraggableSpinBox(dockContentWidget);
    fontSize->setRange(1, 500);
    connect(fontSize, &QSpinBox::valueChanged, this,
            &TextElementEditor::setFontSize);
    layout->addRow("Font size", fontSize);

    fillInput = new BrushInput(dockContentWidget);
    connect(fillInput, &BrushInput::valueChanged, this,
            &TextElementEditor::setFill);
    layout->addRow("Fill", fillInput);

    antialiasedCheckBox = new QCheckBox(dockContentWidget);
    connect(antialiasedCheckBox, &QCheckBox::toggled, this,
            &TextElementEditor::setAntialiased);
    layout->addRow("Antialiased", antialiasedCheckBox);

    strokeWidth = new DraggableDoubleSpinBox(dockContentWidget);
    strokeWidth->setRange(0, 500);
    connect(strokeWidth, &QDoubleSpinBox::valueChanged, this,
            &TextElementEditor::setStrokeWidth);
    layout->addRow("Stroke width", strokeWidth);

    strokeInput = new BrushInput(dockContentWidget);
    connect(strokeInput, &BrushInput::valueChanged, this,
            &TextElementEditor::setStroke);
    layout->addRow("Stroke", strokeInput);

    strokeLineJoin = new QComboBox(dockContentWidget);
    strokeLineJoin->addItem(QIcon::fromTheme("stroke-join-round"), "Round");
    strokeLineJoin->addItem(QIcon::fromTheme("stroke-join-bevel"), "Bevel");
    strokeLineJoin->addItem(QIcon::fromTheme("stroke-join-miter"), "Miter");
    connect(strokeLineJoin, &QComboBox::currentIndexChanged, this,
            &TextElementEditor::setStrokeLineJoin);
    layout->addRow("Stroke line join", strokeLineJoin);

    debugListWidget = new QListWidget(dockContentWidget);
    debugListWidget->setVisible(debug);
    layout->addWidget(debugListWidget);

    dockWidget = mainWindow->dockManager->createDockWidget("Text");
    dockWidget->setWidget(dockContentWidget);
    dockWidget->setIcon(QIcon::fromTheme("draw-text"));
    dockWidget->setFeature(
        ads::CDockWidget::DockWidgetFeature::DockWidgetClosable, false);
    mainWindow->dockManager->addDockWidgetTabToArea(
        dockWidget, mainWindow->propertiesDockWidget->dockAreaWidget());

    updateTimer = new QTimer(this);
    updateTimer->setInterval(50);
    connect(updateTimer, &QTimer::timeout, this,
            &TextElementEditor::updateTimerTicked);
    updateTimer->start();
    resetCursorBlink();

    relayout();
}

QPoint TextElementEditor::offset() {
    FrameInfo frameInfo{scene->currentFrame};
    int alignment = textElement->alignment.get(frameInfo);
    int offsetX = 0;
    if (alignment == 1) {
        offsetX = layout.width / -2;
    } else if (alignment == 2) {
        offsetX = -layout.width;
    }
    return textElement->getBoundingBox(frameInfo).topLeft() -
           QPoint(offsetX, 0);
}

void TextElementEditor::loadValues() {
    TextSpans spans = textElement->text.get({scene->currentFrame});

    if (selectionLength == 0 && !spans.spans.isEmpty()) {
        tempSpan = spans.spans[std::max(selectionStart - 1, 0)];
    }
    if (selectionLength == 0) {
        loadValues(tempSpan);
        return;
    }

    // TODO: multiple values
    int index = selectionStart;
    if (selectionLength == 0) {
        index--;
    }
    if (index >= spans.spans.length()) {
        index = spans.spans.length() - 1;
    }
    if (index < 0) {
        index = 0;
    }
    TextSpan &span = spans.spans[index];
    loadValues(span);
}

void TextElementEditor::loadValues(TextSpan &span) {
    QSignalBlocker blocker{fontSize};
    QSignalBlocker blocker2{fontComboBox};
    QSignalBlocker blocker3{fillInput};
    QSignalBlocker blocker4{antialiasedCheckBox};
    QSignalBlocker blocker5{strokeWidth};
    QSignalBlocker blocker6{strokeInput};
    QSignalBlocker blocker7{strokeLineJoin};

    fontSize->setValue(span.fontSize);
    fontComboBox->setFontValue(span.font);
    fillInput->setValue(span.fill);
    antialiasedCheckBox->setChecked(span.antialiased);
    strokeWidth->setValue(span.strokeWidth);
    strokeInput->setValue(span.stroke);
    switch (span.strokeLineJoin) {
    case FT_STROKER_LINEJOIN_ROUND:
        strokeLineJoin->setCurrentIndex(0);
        break;
    case FT_STROKER_LINEJOIN_BEVEL:
        strokeLineJoin->setCurrentIndex(1);
        break;
    case FT_STROKER_LINEJOIN_MITER:
        strokeLineJoin->setCurrentIndex(2);
        break;
    default:
        break;
    }
}

void TextElementEditor::setSpanProperties(
    std::function<void(TextSpan &)> func) {
    if (selectionLength == 0) {
        func(tempSpan);
        repaintParent();
        return;
    }

    TextSpans spans = textElement->text.get({scene->currentFrame});
    for (int i = selectionStart;
         i < selectionStart + std::max(1, selectionLength); i++) {
        func(spans.spans[i]);
    }
    textElement->text.set(spans, {scene->currentFrame});
    relayout();
}

void TextElementEditor::setFontSize(int newValue) {
    setSpanProperties([newValue](TextSpan &span) { span.fontSize = newValue; });
}

void TextElementEditor::setFont() {
    setSpanProperties([this](TextSpan &span) {
        span.font = this->fontComboBox->fontValue();
    });
}

void TextElementEditor::setFill(Brush value) {
    setSpanProperties([value](TextSpan &span) { span.fill = value; });
}

void TextElementEditor::setAntialiased(bool newValue) {
    setSpanProperties(
        [newValue](TextSpan &span) { span.antialiased = newValue; });
}

void TextElementEditor::setStrokeWidth(double newValue) {
    setSpanProperties(
        [newValue](TextSpan &span) { span.strokeWidth = newValue; });
}

void TextElementEditor::setStroke(Brush value) {
    setSpanProperties([value](TextSpan &span) { span.stroke = value; });
}

void TextElementEditor::setStrokeLineJoin(int value) {
    FT_Stroker_LineJoin lineJoin = FT_STROKER_LINEJOIN_ROUND;
    if (value == 0) {
        lineJoin = FT_STROKER_LINEJOIN_ROUND;
    } else if (value == 1) {
        lineJoin = FT_STROKER_LINEJOIN_BEVEL;
    } else if (value == 2) {
        lineJoin = FT_STROKER_LINEJOIN_MITER_VARIABLE;
    }
    setSpanProperties(
        [lineJoin](TextSpan &span) { span.strokeLineJoin = lineJoin; });
}

void TextElementEditor::relayout() {
    layout = textElement->layTheTextOut({scene->currentFrame});
    TextSpans spans = textElement->text.get({scene->currentFrame});

    if (debug) {
        debugListWidget->clear();
        int index = 0;
        for (const auto &item : layout.items) {
            debugListWidget->addItem(
                QString::number(index) + ": [" + spans.spans[index].text +
                "] " + QString::number(item.startPoint.x()) + "x" +
                QString::number(item.startPoint.y()));
            index++;
        }
    }

    repaintParent();
    loadValues();
}

void TextElementEditor::paint(QPainter &painter) {
    float scale = painter.transform().m11();
    FrameInfo frameInfo = {scene->currentFrame};
    TextSpans spans = textElement->text.get(frameInfo);

    if (layout.items.length() != spans.spans.length()) {
        qWarning()
            << "what is going on. layout.items.length != spans.spans.length";
        return;
    }

    int offsetX = 0;
    int alignment = textElement->alignment.get(frameInfo);
    if (alignment == 1) {
        offsetX = layout.width / -2;
    } else if (alignment == 2) {
        offsetX = -layout.width;
    }

    painter.translate(-offsetX, 0);

    if (spans.spans.isEmpty()) {
        painter.translate(0, tempSpan.fontSize);
    } else {
        painter.translate(0, layout.lineHeights[0]);
    }

    if (selectionLength > 0) {
        for (int i = selectionStart; i < selectionStart + selectionLength;
             i++) {
            auto &item = layout.items[i];
            QPoint selectionStartRect = item.startPoint;
            QRect rect = {selectionStartRect.x(),
                          selectionStartRect.y() - item.height,
                          item.selectionEndPoint.x() - selectionStartRect.x(),
                          item.height};
            painter.setPen(Qt::NoPen);
            QColor color = imageViewer->palette().highlight().color();
            color.setAlpha(120);
            painter.setBrush(color);
            painter.drawRect(rect);
        }
    }
    if (cursorBlinkShowing) {
        QPoint cursorPoint = {0, 0};
        int height = 128;
        int cursorIndex = selectionStart;

        if (selectionLength > 0 && !selectionAnchorLeft) {
            cursorIndex += selectionLength;
        }

        if (cursorIndex > 0) {
            auto &item = layout.items[cursorIndex - 1];
            cursorPoint = item.endPoint;
            height = item.height;
        } else {
            cursorPoint = QPoint{offsetX, 0};
        }
        if (selectionLength == 0) {
            height = tempSpan.fontSize;
        }
        painter.setPen(QPen(Qt::black, 1. / scale));
        painter.setBrush(QColor(255, 255, 255));
        painter.drawRect(QRectF(cursorPoint.x(), cursorPoint.y() - height,
                                2. / scale, height));
    }

    if (debug) {
        for (auto &item : layout.items) {
            {
                QColor color = Qt::blue;
                painter.setPen(color);
                color.setAlpha(30);
                painter.setBrush(color);
                QPolygon polygon;
                polygon << item.startPoint;
                polygon << item.startPoint + QPoint(0, -item.height);
                polygon << item.endPoint + QPoint(0, -item.height);
                polygon << item.endPoint;
                painter.drawPolygon(polygon);
            }
            {
                QColor color = Qt::red;
                painter.setPen(color);
                color.setAlpha(30);
                painter.setBrush(color);
                QPolygon polygon;
                polygon << item.startPoint;
                polygon << item.startPoint + QPoint(0, -item.height);
                polygon << item.selectionEndPoint + QPoint(0, -item.height);
                polygon << item.selectionEndPoint;
                painter.drawPolygon(polygon);
            }
        }
    }
}

void TextElementEditor::passKeyEvent(QKeyEvent *keyEvent) {
    QString addedText = keyEvent->text();
    TextSpans spans = textElement->text.get({scene->currentFrame});

    if (selectionLength > 0) {
        if (keyEvent->key() == Qt::Key_Delete ||
            keyEvent->key() == Qt::Key_Backspace) {

            while (selectionLength > 0) {
                spans.spans.removeAt(selectionStart);
                selectionLength--;
            }

            textElement->text.set(spans, {scene->currentFrame});
            resetCursorBlink();
            relayout();
            return;
        }
    }

    if (keyEvent == QKeySequence::Paste) {
        QClipboard *clipboard = QApplication::clipboard();
        QString text = clipboard->text();
        if (text.isEmpty())
            return;

        int index = 0;
        textElement->blockSignals(true);

        QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);

        QStringList list;
        int start = 0;
        while (finder.toNextBoundary() != -1) {
            int end = finder.position();
            list << text.mid(start, end - start);
            start = end;
        }

        for (auto character : list) {
            QKeyEvent *keyEvent =
                new QKeyEvent(QEvent::KeyPress, 0,
                              Qt::KeyboardModifier::NoModifier, character);
            if (index == list.length() - 1) {
                textElement->blockSignals(false);
            }
            passKeyEvent(keyEvent);
            delete keyEvent;
            index++;
        }
        resetCursorBlink();
        return;
    }

    if (keyEvent == QKeySequence::SelectAll) {
        selectionStart = 0;
        selectionLength = spans.spans.length();
        resetCursorBlink();
        relayout();
        return;
    }

    if (keyEvent->key() == Qt::Key_Left) {
        if (keyEvent->modifiers() & Qt::KeyboardModifier::ShiftModifier) {
            if (selectionLength == 0) {
                selectionAnchorLeft = true;
            }

            if (selectionAnchorLeft) {
                if (selectionStart > 0) {
                    selectionLength = selectionLength + 1;
                }
                selectionStart = std::max(0, selectionStart - 1);
            } else {
                selectionLength = selectionLength - 1;
            }
        } else {
            if (selectionLength == 0) {
                selectionStart = std::max(0, selectionStart - 1);
            } else {
                selectionLength = 0;
            }
        }
        relayout();
        resetCursorBlink();
        return;
    }
    if (keyEvent->key() == Qt::Key_Right) {
        if (keyEvent->modifiers() & Qt::KeyboardModifier::ShiftModifier) {
            if (selectionLength == 0) {
                selectionAnchorLeft = false;
            }

            if (selectionAnchorLeft) {
                selectionLength = selectionLength - 1;
                selectionStart =
                    std::min((int)spans.spans.length(), selectionStart + 1);
            } else {
                if (selectionStart + selectionLength < spans.spans.length()) {
                    selectionLength = selectionLength + 1;
                }
            }
        } else {
            selectionStart =
                std::min((int)spans.spans.length(),
                         selectionStart + std::max(1, selectionLength));
            selectionLength = 0;
        }
        relayout();
        resetCursorBlink();
        return;
    }

    if (keyEvent->key() == Qt::Key_Delete) {
        if (selectionStart == spans.spans.length()) {
            return;
        }

        spans.spans.removeAt(selectionStart);

        textElement->text.set(spans, {scene->currentFrame});
        relayout();
        resetCursorBlink();
        return;
    }

    if (keyEvent->key() == Qt::Key_Backspace) {
        if (selectionStart == 0) {
            return;
        }

        spans.spans.removeAt(selectionStart - 1);
        selectionStart--;

        textElement->text.set(spans, {scene->currentFrame});
        relayout();
        resetCursorBlink();
        return;
    }

    TextSpan span;
    if (selectionLength == 0) {
        span = tempSpan;
    } else {
        span = spans.spans[selectionStart];
    }

    if (addedText == "\n" || keyEvent->key() == Qt::Key_Enter ||
        keyEvent->key() == Qt::Key_Return) {
        addedText = " ";
        span.newLine = true;
    } else {
        span.newLine = false;
    }

    if (addedText.isEmpty())
        return;

    if (keyEvent->modifiers() & Qt::KeyboardModifier::ControlModifier)
        return;

    while (selectionLength > 0) {
        spans.spans.removeAt(selectionStart);
        selectionLength--;
    }

    FontInfo *fontInfo = textElement->fontManager->getFont(
        span.font, span.fontSize, span.antialiased, {});
    char32_t codepoint = addedText.toStdU32String()[0];
    auto charIndex = FT_Get_Char_Index(fontInfo->face, codepoint);
    bool unavailable = charIndex == 0;
    if (unavailable) {
        FcCharSet *charset = FcCharSetCreate();
        FcCharSetAddChar(charset, codepoint);

        FcPattern *pattern = FcPatternCreate();
        FcPatternAddCharSet(pattern, FC_CHARSET, charset);

        FcConfigSubstitute(nullptr, pattern, FcMatchPattern);
        FcDefaultSubstitute(pattern);

        FcResult result;
        FcPattern *font = FcFontMatch(nullptr, pattern, &result);
        if (result != FcResultMatch || !font) {
            FcPatternDestroy(pattern);
        } else {
            FcChar8 *rawFileName;
            FcChar8 *rawFamily;
            FcChar8 *rawStyle;
            int fontIndex;
            FcPatternGetString(font, FC_FILE, 0, &rawFileName);
            FcPatternGetInteger(font, FC_INDEX, 0, &fontIndex);
            FcPatternGetString(font, FC_FAMILY, 0, &rawFamily);
            FcPatternGetString(font, FC_STYLE, 0, &rawStyle);

            FcChar8 *patternString = FcNameUnparse(font);

            span.font = {std::string((char *)rawFileName), fontIndex,
                         std::string((char *)rawFamily) + " " +
                             std::string((char *)rawStyle),
                         std::string((char *)patternString)};

            FcPatternDestroy(font);

            FcPatternDestroy(pattern);
        }
    }

    span.text = addedText;
    spans.spans.insert(selectionStart, span);

    selectionLength = 0;
    selectionStart += 1;

    textElement->text.set(spans, {scene->currentFrame});
    relayout();
    resetCursorBlink();
}

int TextElementEditor::getSelectionIndexFromPosition(
    const QPoint &pixelPosition) {

    QPoint offset = this->offset();
    QPoint pos = pixelPosition - offset;
    if (pos.y() < 0) {
        return 0;
    }

    pos.setY(pos.y() - layout.lineHeights[0]);

    int index = 0;
    int lineAtPosition = layout.lineHeights.length() - 1;
    int firstIndexInLine = -1;
    int lastIndexInLine = 0;

    int y = 0;
    for (int i = 0; i < layout.lineHeights.length(); i++) {
        if (pos.y() < y) {
            lineAtPosition = i;
            break;
        }
        y += layout.lineHeights[i];
    }

    for (const auto &item : layout.items) {
        int height = layout.lineHeights[item.line];
        QRect rect = {item.startPoint.x(), item.startPoint.y() - height,
                      item.selectionEndPoint.x() - item.startPoint.x(), height};

        if (rect.contains(pos)) {
            if (pos.x() > rect.x() + rect.width() / 2) {
                if (index < layout.items.length() - 1) {
                    if (layout.items[index + 1].line == item.line) {
                        return index + 1;
                    }
                } else {
                    return index + 1;
                }
            }
            return index;
        }

        if (item.line == lineAtPosition) {
            if (firstIndexInLine == -1) {
                firstIndexInLine = index;
            }
            lastIndexInLine = index;
        }

        index++;
    }

    if (lineAtPosition == layout.lineHeights.length() - 1) {
        // Hack for last line because there's no new line item item there
        lastIndexInLine = layout.items.length();
    }

    if (firstIndexInLine == -1)
        firstIndexInLine = 0;

    if (pos.x() < 0) {
        return firstIndexInLine;
    } else {
        return lastIndexInLine;
    }
}

bool TextElementEditor::mousePressEvent(const QPoint &pixelPosition,
                                        QMouseEvent *event) {
    if (hoveringText && event->button() == Qt::LeftButton) {
        mouseSelectionStart = getSelectionIndexFromPosition(pixelPosition);
        selectionStart = mouseSelectionStart;
        selectionLength = 0;
        selectionAnchorLeft = false;
        resetCursorBlink();
        relayout();
        return true;
    }
    return false;
}

bool TextElementEditor::mouseMoveEvent(const QPoint &pixelPosition,
                                       QMouseEvent *event) {
    QRect rect = textElement->getBoundingBox({scene->currentFrame});

    if (event->buttons() & Qt::LeftButton) {
        if (hoveringText) {
            int selectionEnd = getSelectionIndexFromPosition(pixelPosition);
            if (selectionEnd < mouseSelectionStart) {
                selectionStart = selectionEnd;
                selectionLength = mouseSelectionStart - selectionEnd;
                selectionAnchorLeft = true;
            } else {
                selectionStart = mouseSelectionStart;
                selectionLength = selectionEnd - mouseSelectionStart;
                selectionAnchorLeft = false;
            }
            resetCursorBlink();
            relayout();
        }
    } else {
        hoveringText = false;
        if (rect.adjusted(16, 16, -16, -16).contains(pixelPosition)) {
            hoveringText = true;
            cursor = Qt::CursorShape::IBeamCursor;
        } else if (rect.contains(pixelPosition)) {
            cursor = Qt::CursorShape::OpenHandCursor;
        } else {
            cursor = Qt::CursorShape::BlankCursor;
        }

        emit cursorChanged();
    }

    return false;
}

bool TextElementEditor::mouseReleaseEvent(const QPoint &pixelPosition,
                                          QMouseEvent *event) {
    if (hoveringText && event->button() == Qt::LeftButton) {
        return true;
    }
    return false;
}

void TextElementEditor::resetCursorBlink() {
    cursorBlinkShowing = true;
    lastCursorBlink = QDateTime::currentMSecsSinceEpoch();
    repaintParent();
}

void TextElementEditor::updateTimerTicked() {
    int cursorFlashTime = QApplication::cursorFlashTime();
    int currentTime = QDateTime::currentMSecsSinceEpoch();
    int cursorBlinkElapsed = currentTime - lastCursorBlink;
    if (cursorBlinkElapsed > cursorFlashTime / 2) {
        cursorBlinkShowing = !cursorBlinkShowing;
        lastCursorBlink = currentTime;
        repaintParent();
    }
}

TextElementEditor::~TextElementEditor() { dockWidget->deleteDockWidget(); }
