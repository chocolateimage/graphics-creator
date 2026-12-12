#include "element_button.hpp"
#include "animatable/element/group_element.hpp"
#include "shared.hpp"
#include "timeline.hpp"
#include <QApplication>
#include <QClipboard>
#include <QDrag>
#include <QHBoxLayout>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>

TimelineElementButton::TimelineElementButton(Element *element,
                                             TimelineWidget *timelineWidget,
                                             int indent)
    : QPushButton(timelineWidget->timelineLeftContents), element(element),
      timelineWidget(timelineWidget) {
    bool selected = timelineWidget->scene->selectedElements.contains(element);
    setObjectName("timelineElementButton");
    setStyleSheet("#timelineElementButton {"
                  "   text-align: left;"
                  "   background: transparent;"
                  "   border-radius: 0px;"
                  "   font-weight: 600;"
                  "   border-top: 1px solid palette(midlight);"
                  "}"
                  "#timelineElementButton:hover {"
                  "   background: rgba(128,128,128,0.1);"
                  "}"
                  "#timelineElementButton[flat=\"false\"] {"
                  "   background: rgba(128,128,128,0.25);"
                  "   border-left: 3px solid palette(accent);"
                  "}"
                  "#timelineElementButton:pressed {"
                  "   background: rgba(128,128,128,0.3);"
                  "}");
    QHBoxLayout *lay = new QHBoxLayout(this);
    lay->setContentsMargins(8 + indent, 0, 8, 0);
    lay->setSpacing(0);

    QPushButton *collapseButton = new QPushButton(this);
    collapseButton->setFlat(true);
    collapseButton->setFixedWidth(24);
    if (element->collapsed) {
        collapseButton->setIcon(QIcon::fromTheme("arrow-right"));
        collapseButton->setToolTip("Expand");
    } else {
        collapseButton->setIcon(QIcon::fromTheme("arrow-down"));
        collapseButton->setToolTip("Collapse");
    }
    connect(collapseButton, &QPushButton::clicked, this,
            &TimelineElementButton::collapseClicked);
    lay->addWidget(collapseButton);

    objectNameLabel = new QLabel(this);
    objectNameLabel->setText(element->objectName());
    lay->addWidget(objectNameLabel);

    lay->addStretch();

    visibilityButton = new QPushButton(this);
    visibilityButton->setFlat(true);
    visibilityButton->setFixedWidth(24);
    visibilityUpdated();
    connect(visibilityButton, &QPushButton::clicked, this,
            &TimelineElementButton::visibilityClicked);
    lay->addWidget(visibilityButton);

    setFixedHeight(OBJECT_TRACK_HEIGHT);
    setFlat(!selected);

    connect(element, &Element::objectNameChanged, this,
            &TimelineElementButton::elementNameChanged);
    connect(element, &Element::visibilityUpdated, this,
            &TimelineElementButton::visibilityUpdated);
    connect(this, &QPushButton::clicked, this,
            &TimelineElementButton::clickedSlot);

    opacityEffect = new QGraphicsOpacityEffect(this);
    opacityEffect->setOpacity(1);
    setGraphicsEffect(opacityEffect);
}

void TimelineElementButton::visibilityClicked() {
    element->setVisible(!element->visible);
}

void TimelineElementButton::visibilityUpdated() {
    if (element->visible) {
        visibilityButton->setToolTip("Hide");
        visibilityButton->setIcon(QIcon::fromTheme("view-visible"));
    } else {
        visibilityButton->setToolTip("Show");
        visibilityButton->setIcon(QIcon::fromTheme("view-visible-off"));
    }
}

void TimelineElementButton::copyKeyframes() {
    QClipboard *clipboard = QApplication::clipboard();
    QJsonObject object;
    object["type"] = "elementKeyframes";
    object["element"] = element->serializeAnimatable();
    QJsonArray effectsArray;
    for (auto effect : element->effects) {
        QJsonObject effectInfo;
        effectInfo["type"] = "effectKeyframes";
        effectInfo["effectType"] = effect->effectName();
        effectInfo["effect"] = effect->serializeAnimatable();
        effectsArray.append(effectInfo);
    }
    object["effects"] = effectsArray;

    QJsonDocument doc;
    doc.setObject(object);
    clipboard->setText(doc.toJson());
}

void TimelineElementButton::replacePasteKeyframes() {
    QClipboard *clipboard = QApplication::clipboard();
    QString str = clipboard->text();
    QJsonDocument doc = QJsonDocument::fromJson(str.toUtf8());
    QJsonObject obj = doc.object();
    if (obj["type"] != "elementKeyframes") {
        QMessageBox::critical(nullptr, "Error", "Invalid clipboard format");
        return;
    }

    QList<Element *> elements = timelineWidget->scene->selectedElements;

    for (auto element : elements) {
        element->deserializeAnimatable(obj["element"].toObject(),
                                       LATEST_FILE_VERSION);
        QJsonArray effectsArray = obj["effects"].toArray();
        QMap<QString, int> howOftenEffectCameUp;
        for (QJsonValue effectValue : effectsArray) {
            QJsonObject effectObject = effectValue.toObject();
            QString effectType = effectObject["effectType"].toString();

            int cameUpCount = howOftenEffectCameUp.contains(effectType)
                                  ? howOftenEffectCameUp[effectType]
                                  : 0;

            Effect *effect = element->getEffect(effectType, cameUpCount);
            if (effect) {
                effect->deserializeAnimatable(effectObject["effect"].toObject(),
                                              LATEST_FILE_VERSION);
            }

            cameUpCount++;
            howOftenEffectCameUp[effectType] = cameUpCount;
        }
    }
}

void TimelineElementButton::elementNameChanged(const QString &objectName) {
    objectNameLabel->setText(objectName);
}

void TimelineElementButton::collapseClicked() {
    element->collapsed = !element->collapsed;
    QTimer::singleShot(0, timelineWidget, &TimelineWidget::updateContents);
}

void TimelineElementButton::clickedSlot() {
    Scene *scene = timelineWidget->scene;
    auto modifiers = QApplication::queryKeyboardModifiers();
    // TODO: Shift should select range
    if (modifiers.testFlag(Qt::ControlModifier) ||
        modifiers.testFlag(Qt::ShiftModifier)) {
        QList<Element *> newSelected = scene->selectedElements;
        if (newSelected.contains(element)) {
            newSelected.removeOne(element);
        } else {
            newSelected.append(element);
        }
        scene->selectElements(newSelected);
    } else {
        scene->selectElements({element});
    }
}

void TimelineElementButton::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        dragStartPosition = event->pos();
    }
    if (event->button() == Qt::RightButton) {
        if (!timelineWidget->scene->selectedElements.contains(element)) {
            clickedSlot();
        }

        QMenu menu;

        QAction *ungroupAction = nullptr;
        GroupElement *groupElement = dynamic_cast<GroupElement *>(element);
        if (groupElement) {
            ungroupAction = menu.addAction("Ungroup");
            ungroupAction->setIcon(QIcon::fromTheme("object-ungroup"));
        }

        QAction *copyAction = menu.addAction(QIcon::fromTheme("edit-copy"),
                                             "Copy all keyframes to clipboard");

        QClipboard *clipboard = QApplication::clipboard();
        const QMimeData *mimeData = clipboard->mimeData();
        QAction *pasteAction =
            menu.addAction(QIcon::fromTheme("edit-paste"),
                           "Replace all keyframes from clipboard");
        pasteAction->setDisabled(true);
        if (mimeData->hasText()) {
            if (mimeData->text().startsWith('{')) {
                pasteAction->setDisabled(false);
            }
        }

        QAction *action = menu.exec(QCursor::pos());

        if (action == nullptr) {
        } else if (action == ungroupAction) {
            groupElement->ungroup();
        } else if (action == copyAction) {
            copyKeyframes();
        } else if (action == pasteAction) {
            replacePasteKeyframes();
        }
    }

    return QPushButton::mousePressEvent(event);
}

void TimelineElementButton::mouseMoveEvent(QMouseEvent *event) {
    if (!(event->buttons() & Qt::LeftButton))
        return QPushButton::mouseMoveEvent(event);
    if ((event->pos() - dragStartPosition).manhattanLength() <
        QApplication::startDragDistance())
        return QPushButton::mouseMoveEvent(event);

    QDrag *drag = new QDrag(this);
    QMimeData *mimeData = new QMimeData();
    // This is some very cursed code :')
    mimeData->setData(ELEMENT_DRAG_MIME_TYPE,
                      QString::number((uint64_t)(element)).toUtf8());
    QPixmap preview = grab();
    drag->setPixmap(preview);
    drag->setHotSpot(dragStartPosition);
    drag->setMimeData(mimeData);

    opacityEffect->setOpacity(0.1);
    Qt::DropAction dropAction = drag->exec(Qt::MoveAction);
    opacityEffect->setOpacity(1);
}
