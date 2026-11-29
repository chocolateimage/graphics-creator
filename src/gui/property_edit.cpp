#include "property_edit.hpp"
#include "brush_input.hpp"
#include "color_button.hpp"
#include "draggable_spinbox.hpp"
#include "fontcombobox.hpp"
#include "line.hpp"
#include "shared.hpp"
#include <KIconColors>
#include <KIconLoader>
#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QPainter>
#include <QPlainTextEdit>
#include <QSlider>
#include <QToolButton>

static std::vector<std::string> EASING_NAMES = {"",

                                                "constant",

                                                "easeInQuad",
                                                "easeOutQuad",
                                                "easeInOutQuad",
                                                "easeInCubic",
                                                "easeOutCubic",
                                                "easeInOutCubic",
                                                "easeInQuart",
                                                "easeOutQuart",
                                                "easeInOutQuart",
                                                "easeInQuint",
                                                "easeOutQuint",
                                                "easeInOutQuint",
                                                "easeInSine",
                                                "easeOutSine",
                                                "easeInOutSine",
                                                "easeInExpo",
                                                "easeOutExpo",
                                                "easeInOutExpo",
                                                "easeInCirc",
                                                "easeOutCirc",
                                                "easeInOutCirc",
                                                "easeInBack",
                                                "easeOutBack",
                                                "easeInOutBack",
                                                "easeInElastic",
                                                "easeOutElastic",
                                                "easeInOutElastic",
                                                "easeInBounce",
                                                "easeOutBounce",
                                                "easeInOutBounce"};

PropertyToggleAnimationButton::PropertyToggleAnimationButton(
    Mode mode, bool completelyFlat, Scene *scene, PropertyBase *property,
    QWidget *parent)
    : QPushButton(parent), scene(scene), property(property),
      completelyFlat(completelyFlat), mode(mode) {
    setFocusPolicy(Qt::FocusPolicy::NoFocus);
    animationUpdated(property);

    connect(this, &QPushButton::clicked, this,
            &PropertyToggleAnimationButton::toggleAnimationClicked);
    connect(scene, &Scene::frameChanged, this,
            &PropertyToggleAnimationButton::frameChanged);
    connect(property->animatable, &Animatable::propertyIsAnimatingUpdated, this,
            &PropertyToggleAnimationButton::animationUpdated);
    connect(property->animatable, &Animatable::propertyUpdated, this,
            &PropertyToggleAnimationButton::frameChanged);
}

void PropertyToggleAnimationButton::animationUpdated(
    PropertyBase *updatedProperty) {
    if (updatedProperty != property)
        return;

    if (property->isAnimating) {
        KIconColors colors;
        if (completelyFlat) {
            colors.setText(palette().accent().color());
        }
        if (property->locked) {
            setIcon(KDE::icon("lock", colors));
            setToolTip("Disable lock");
        } else {
            setIcon(KDE::icon("keyframe", colors));
            if (mode == Mode::Keyframe) {
                setToolTip("Add/remove keyframe");
            } else {
                setToolTip("Disable animation. Press shift while toggling to "
                           "temporarily lock value to current frame.");
            }
        }
    } else {
        setIcon(QIcon::fromTheme("keyframe-disable"));
        setToolTip("Enable animation");
    }
    frameChanged();
}

void PropertyToggleAnimationButton::toggleAnimationClicked() {
    bool shouldLock = (QApplication::keyboardModifiers() &
                       Qt::KeyboardModifier::ShiftModifier) &&
                      property->isAnimating;

    FrameInfo frameInfo = {scene->currentFrame};
    if (shouldLock || property->locked) {
        property->toggleLock(frameInfo);
    } else if (mode == Mode::Animation || !property->isAnimating) {
        property->toggleAnimating(frameInfo);
    } else if (mode == Mode::Keyframe) {
        if (property->has(scene->currentFrame)) {
            property->remove(scene->currentFrame);
        } else {
            property->addToPosition(frameInfo);
        }
    }
    clearFocus();
}

void PropertyToggleAnimationButton::frameChanged() {
    if (completelyFlat || !property->isAnimating) {
        setFlat(true);
        return;
    }
    setFlat(false);
    if (property->has(scene->currentFrame)) {
        setStyleSheet("QPushButton {background: rgba(50,255,30,0.2)}");
    } else {
        setStyleSheet("QPushButton {background: rgba(255,255,0,0.2)}");
    }
}

PropertyEdit::PropertyEdit(PropertyBase *property, Scene *scene,
                           QWidget *parent)
    : QWidget(parent), property(property), scene(scene) {
    auto lay = new QHBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);

    auto variant = property->toVariant({scene->currentFrame});
    auto variantType = variant.type();
    QWidget *widget{nullptr};
    int min = INT_MIN;
    int max = INT_MAX;

    if (variantType == VariantTypeEnum::None) {
        auto line = new HorizontalLine(this);
        line->setSizePolicy(QSizePolicy::Policy::Expanding,
                            QSizePolicy::Policy::Minimum);
        widget = line;
    } else if (variantType == VariantTypeEnum::String) {
        // TODO: undo
        auto input = new QPlainTextEdit(this);
        input->setProperty("_breeze_force_frame", true);

        input->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        input->setFixedHeight(50);
        input->setPlainText(QString::fromStdString(variant.get<std::string>()));
        connect(input, &QPlainTextEdit::textChanged, this,
                [this, input]() { set(input->toPlainText().toStdString()); });
        widget = input;
    } else if (variantType == VariantTypeEnum::Int) {
        bool hasSlider = false;

        auto propertyTyped = (Property<int> *)property;

        if (propertyTyped->hasMin) {
            min = propertyTyped->min;
        }
        if (propertyTyped->hasMax) {
            max = propertyTyped->max;
        }

        if (hasSlider) {
            // TODO: undo
            auto input = new QSlider(this);
            input->setOrientation(Qt::Horizontal);
            input->setMinimum(min);
            input->setMaximum(max);
            input->setValue(variant.get<int>());
            connect(input, &QSlider::valueChanged, this,
                    [this](int value) { set(value); });
            widget = input;
        } else if (!propertyTyped->enumList.empty()) {
            auto input = new QComboBox(this);
            inputComboBox1 = input;
            for (const auto &item : propertyTyped->enumList) {
                input->addItem(QString::fromStdString(item));
            }
            input->setCurrentIndex(variant.get<int>());

            connect(input, &QComboBox::currentIndexChanged, this,
                    [this](int value) {
                        beginEditing();
                        set(value);
                        finishEditing();
                    });
            widget = input;
        } else {
            auto input = new DraggableSpinBox(this);
            inputSpinBox1 = input;
            input->setMinimum(min);
            input->setMaximum(max);
            input->setSuffix(QString::fromStdString(propertyTyped->suffix));
            input->setValue(variant.get<int>());
            connect(input, &DraggableSpinBox::editingFinished, this,
                    [this]() { finishEditing(); });
            connect(input, &DraggableSpinBox::valueChanged, this,
                    [this](int value) {
                        beginEditing();
                        set(value);
                    });
            widget = input;
        }
    } else if (variantType == VariantTypeEnum::Double) {
        auto input = new DraggableDoubleSpinBox(this);
        inputDoubleSpinBox1 = input;

        auto propertyTyped = (Property<double> *)property;
        if (propertyTyped->hasMin) {
            min = propertyTyped->min;
        }
        if (propertyTyped->hasMax) {
            max = propertyTyped->max;
        }

        input->setMinimum(min);
        input->setMaximum(max);
        input->setSuffix(QString::fromStdString(propertyTyped->suffix));
        input->setValue(variant.get<double>());
        input->multiplier = property->stepMultiplier;
        connect(input, &DraggableDoubleSpinBox::editingFinished, this,
                [this]() { finishEditing(); });
        connect(input, &DraggableDoubleSpinBox::valueChanged, this,
                [this](double value) {
                    beginEditing();
                    set(value);
                });
        widget = input;
    } else if (variantType == VariantTypeEnum::Vector2DInt) {
        widget = new QWidget(this);
        auto layout = new QHBoxLayout(widget);
        layout->setContentsMargins(0, 0, 0, 0);

        auto value = variant.get<Vector2DInt>();

        auto inputX = new DraggableSpinBox(this);
        inputX->setMinimum(min);
        inputX->setMaximum(max);
        inputX->setMinimumWidth(50);
        inputX->setValue(value.x);

        auto inputY = new DraggableSpinBox(this);
        inputY->setMinimum(min);
        inputY->setMaximum(max);
        inputY->setMinimumWidth(50);
        inputY->setValue(value.y);

        // auto pickButton = new QToolButton(this);
        // pickButton->setToolTip("Pick position from preview");
        // pickButton->setIcon(QIcon::fromTheme("select"));

        layout->addWidget(inputX);
        layout->addWidget(inputY);
        // layout->addWidget(pickButton);

        connect(inputX, &DraggableSpinBox::valueChanged, this,
                [this, inputY](int value) {
                    beginEditing();
                    set((Vector2DInt){value, inputY->value()});
                });
        connect(inputY, &DraggableSpinBox::valueChanged, this,
                [this, inputX](int value) {
                    beginEditing();
                    set((Vector2DInt){inputX->value(), value});
                });
        connect(inputX, &DraggableSpinBox::editingFinished, this,
                [this]() { finishEditing(); });
        connect(inputY, &DraggableSpinBox::editingFinished, this,
                [this]() { finishEditing(); });
        // connect(pickButton, &QToolButton::clicked, this, [this,
        // optionLabel]() {
        //     previewWidget->beginPicking(QString::fromStdString(optionId),
        //                                 "Pick \"" + optionLabel + "\"",
        //                                 ImageViewer::PickType::Point);
        // });
    } else if (variantType == VariantTypeEnum::Vector2DFloat) {
        widget = new QWidget(this);
        auto layout = new QHBoxLayout(widget);
        layout->setContentsMargins(0, 0, 0, 0);

        auto value = variant.get<Vector2DFloat>();

        auto inputX = new DraggableDoubleSpinBox(this);
        inputX->setMinimum(min);
        inputX->setMaximum(max);
        inputX->setValue(value.x);
        inputX->setMinimumWidth(50);
        inputX->multiplier = property->stepMultiplier;

        auto inputY = new DraggableDoubleSpinBox(this);
        inputY->setMinimum(min);
        inputY->setMaximum(max);
        inputY->setValue(value.y);
        inputY->setMinimumWidth(50);
        inputY->multiplier = property->stepMultiplier;

        layout->addWidget(inputX);
        layout->addWidget(inputY);

        connect(inputX, &DraggableDoubleSpinBox::valueChanged, this,
                [this, inputY](double value) {
                    beginEditing();
                    set((Vector2DFloat){(float)value, (float)inputY->value()});
                });
        connect(inputY, &DraggableDoubleSpinBox::valueChanged, this,
                [this, inputX](double value) {
                    beginEditing();
                    set((Vector2DFloat){(float)inputX->value(), (float)value});
                });
        connect(inputX, &DraggableDoubleSpinBox::editingFinished, this,
                [this]() { finishEditing(); });
        connect(inputY, &DraggableDoubleSpinBox::editingFinished, this,
                [this]() { finishEditing(); });
    } else if (variantType == VariantTypeEnum::Color) {
        auto value = variant.get<Color>();
        auto colorButton = new ColorButton(value.toQColor(), this);
        connect(colorButton, &ColorButton::colorChanged, this,
                [this](const QColor &newColor) {
                    beginEditing();
                    set((Color){newColor.red(), newColor.green(),
                                newColor.blue(), newColor.alpha()});
                    finishEditing();
                });
        widget = colorButton;
    } else if (variantType == VariantTypeEnum::Font) {
        auto fontWidget = new FontComboBox(this);
        fontWidget->setSizePolicy(QSizePolicy::Policy::Expanding,
                                  QSizePolicy::Policy::Fixed);
        auto value = variant.get<Font>();
        if (!value.path.empty()) {
            fontWidget->setFontValue(value);
        }
        connect(fontWidget, &FontComboBox::currentTextChanged, this,
                [this, fontWidget]() {
                    beginEditing();
                    set(fontWidget->fontValue());
                    finishEditing();
                });

        widget = fontWidget;
    } else if (variantType == VariantTypeEnum::Bool) {
        auto input = new QCheckBox(this);
        input->setChecked(variant.get<bool>());
        connect(input, &QCheckBox::checkStateChanged, this,
                [this](Qt::CheckState checkState) {
                    beginEditing();
                    set(checkState == Qt::CheckState::Checked);
                    finishEditing();
                });
        widget = input;
    } else if (variantType == VariantTypeEnum::Easing) {

        QStringList displayNames = {
            "Linear/Constant",

            "Constant",

            "Quad In",         "Quad Out",     "Quad In Out",    "Cubic In",
            "Cubic Out",       "Cubic In Out", "Quart In",       "Quart Out",
            "Quart In Out",    "Quint In",     "Quint Out",      "Quint In Out",
            "Sine In",         "Sine Out",     "Sine In Out",    "Expo In",
            "Expo Out",        "Expo In Out",  "Circ In",        "Circ Out",
            "Circ In Out",     "Back In",      "Back Out",       "Back In Out",
            "Elastic In",      "Elastic Out",  "Elastic In Out", "Bounce In",
            "Bounce Out",      "Bounce In Out"};
        auto input = new QComboBox(this);
        inputComboBox1 = input;
        input->view()->setMinimumWidth(150);

        for (size_t i = 0; i < EASING_NAMES.size(); i++) {
            const auto &easingName = EASING_NAMES[i];
            if (easingName == "constant") {
                input->addItem(QIcon::fromTheme("discrete"), displayNames[i]);
            } else {
                QPixmap pixmap(24, 24);
                pixmap.fill(Qt::transparent);
                QPainter pixmapPainter(&pixmap);
                pixmapPainter.setPen(Qt::NoPen);
                auto function = Easing{easingName}.toFunction();
                for (int x = 0; x < pixmap.width(); x++) {
                    double xValue = function((double)x / (pixmap.width() - 1));
                    pixmapPainter.setBrush(palette().text());
                    int xHeight = qRound(xValue * (pixmap.height() - 8));
                    if (xHeight == 0) {
                        xHeight = 1;
                    }
                    int y = pixmap.height() - xHeight - 4;
                    pixmapPainter.drawRect(x, y, 1, xHeight);
                }
                pixmapPainter.end();
                QIcon previewIcon(pixmap);

                input->addItem(previewIcon, displayNames[i]);
            }
        }

        auto value = variant.get<Easing>();
        input->setCurrentIndex(std::find(EASING_NAMES.begin(),
                                         EASING_NAMES.end(),
                                         value.easingCurve) -
                               EASING_NAMES.begin());
        connect(input, &QComboBox::currentIndexChanged, this,
                [this](int index) {
                    beginEditing();
                    set(Easing{EASING_NAMES[index]});
                    finishEditing();
                });
        widget = input;
    } else if (variantType == VariantTypeEnum::Brush) {
        auto input = new BrushInput(this);
        Brush value = variant.get<Brush>();
        input->setValue(value);
        connect(input, &BrushInput::valueChanged, this, [this](Brush newValue) {
            beginEditing();
            set(newValue);
        });
        connect(input, &BrushInput::editingFinished, this,
                [this]() { finishEditing(); });
        widget = input;
    } else if (variantType == VariantTypeEnum::TextSpans ||
               variantType == VariantTypeEnum::Path) {
        auto button = new QPushButton(this);
        button->setText("Edit");
        button->setIcon(QIcon::fromTheme("document-edit"));
        connect(button, &QPushButton::clicked, this, [this]() {
            ((Element *)this->property->animatable)->setEditMode(true);
        });
        widget = button;
    } else if (variantType == VariantTypeEnum::ElementSelection) {
        widget = new QWidget(this);
        auto layout = new QHBoxLayout(widget);
        layout->setContentsMargins(0, 0, 0, 0);

        auto value = variant.get<ElementSelection>();

        auto inputElement = new QComboBox(this);
        inputElement->setSizeAdjustPolicy(
            QComboBox::SizeAdjustPolicy::AdjustToMinimumContentsLengthWithIcon);
        inputElement->setSizePolicy(QSizePolicy::Policy::Expanding,
                                    QSizePolicy::Policy::Fixed);
        int index = 0;
        int selectedIndex = -1;
        for (auto element : scene->elements) {
            inputElement->addItem(element->objectName(), element->id);
            if (element->id == value.elementId) {
                selectedIndex = index;
            }
            index++;
        }

        inputElement->setCurrentIndex(selectedIndex);

        auto inputType = new QComboBox(this);
        inputType->addItem("Source");
        inputType->addItem("Final");
        inputType->setCurrentIndex(value.frameType);
        inputType->setSizePolicy(QSizePolicy::Policy::Minimum,
                                 QSizePolicy::Policy::Fixed);

        layout->addWidget(inputElement);
        layout->addWidget(inputType);

        auto inputUpdated = [this, inputElement, inputType]() {
            beginEditing();
            ElementSelection elementSelection;
            elementSelection.elementId = inputElement->currentData().toString();
            elementSelection.frameType =
                (ElementSelection::FrameType)inputType->currentIndex();
            set(elementSelection);
            finishEditing();
        };

        connect(inputElement, &QComboBox::currentIndexChanged, this,
                inputUpdated);
        connect(inputType, &QComboBox::currentIndexChanged, this, inputUpdated);
    }

    if (widget) {
        lay->addWidget(widget);
    }

    connect(property->animatable, &Animatable::propertyUpdated, this,
            &PropertyEdit::propertyUpdated);
    connect(property->animatable, &Animatable::propertyIsAnimatingUpdated, this,
            &PropertyEdit::animationUpdated);
    animationUpdated(property);
}

template <typename T> void PropertyEdit::set(T newValue) {
    auto property = (Property<T> *)this->property;
    property->set(newValue, {scene->currentFrame});
}

void PropertyEdit::propertyUpdated(PropertyBase *updatedProperty) {
    if (updatedProperty != property)
        return;

    auto variant = property->toVariant({scene->currentFrame});
    auto variantType = variant.type();

    switch (variantType) {
    case VariantTypeEnum::Int: {
        if (inputSpinBox1) {
            QSignalBlocker blocker(inputSpinBox1);
            inputSpinBox1->setValue(variant.get<int>());
        } else if (inputComboBox1) {
            QSignalBlocker blocker(inputComboBox1);
            inputComboBox1->setCurrentIndex(variant.get<int>());
        } else {
            assert(false);
        }
    } break;
    case VariantTypeEnum::Double: {
        if (inputDoubleSpinBox1) {
            QSignalBlocker blocker(inputDoubleSpinBox1);
            inputDoubleSpinBox1->setValue(variant.get<double>());
        } else {
            assert(false);
        }
    } break;
    case VariantTypeEnum::Easing: {
        if (inputComboBox1) {
            QSignalBlocker blocker(inputComboBox1);
            inputComboBox1->setCurrentIndex(
                std::find(EASING_NAMES.begin(), EASING_NAMES.end(),
                          variant.get<Easing>().easingCurve) -
                EASING_NAMES.begin());
        } else {
            assert(false);
        }
    } break;
    default: {
    } break;
    }
}

void PropertyEdit::animationUpdated(PropertyBase *updatedProperty) {
    if (updatedProperty != property)
        return;

    setDisabled(property->locked);
}

class PropertyEditCommand : public QUndoCommand {
  public:
    PropertyEditCommand(Scene *scene, PropertyBase *property,
                        QJsonObject oldObj, QJsonObject newObj)
        : scene(scene), property(property), oldObj(oldObj), newObj(newObj) {
        setText("Change " + property->getDisplayName());
    }
    ~PropertyEditCommand() {}

    Scene *scene;
    PropertyBase *property;
    QJsonObject oldObj;
    QJsonObject newObj;
    bool didDo{false};

    void undo() override {
        property->deserialize(oldObj, LATEST_FILE_VERSION);
        property->animatable->_propertyUpdated(property);
        scene->selectElements(scene->selectedElements); // hack
    }
    void redo() override {
        if (!didDo) {
            didDo = true;
            return;
        }
        property->deserialize(newObj, LATEST_FILE_VERSION);
        property->animatable->_propertyUpdated(property);
        scene->selectElements(scene->selectedElements); // hack
    }
};

void PropertyEdit::beginEditing() {
    if (isEditing) {
        return;
    }
    isEditing = true;
    savedState = property->serialize();
}

void PropertyEdit::finishEditing() {
    if (!isEditing) {
        return;
    }
    isEditing = false;
    PropertyEditCommand *command = new PropertyEditCommand(
        scene, property, std::move(savedState), property->serialize());
    scene->undoStack->push(command);
}
