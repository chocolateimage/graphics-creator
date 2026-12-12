#include "element.hpp"
#include "animatable/effect/effect_list.hpp"
#include "scene.hpp"
#include <KMessageBox>
#include <QDebug>

Rect ElementRender::getRenderBox() {
    return {x.get(), y.get(), w.get(), h.get()};
}

AnimatableRender *Element::toRender(const FrameInfo &frameInfo) {
    ElementRender *render = (ElementRender *)Animatable::toRender(frameInfo);
    render->id = id;
    render->visible = visible;
    render->startFrame = startFrame;
    render->durationFrames = durationFrames;
    render->parentId = parentId;
    for (auto effect : effects) {
        if (!effect->enabled)
            continue;

        EffectRender *effectRender =
            (EffectRender *)effect->toRender(frameInfo);
        effectRender->element = render;
        render->effects.push_back(effectRender);
    }
    return render;
}

QRect Element::getRawBoundingBox(const FrameInfo &frameInfo) {
    return {x.get(frameInfo), y.get(frameInfo), w.get(frameInfo),
            h.get(frameInfo)};
}

QRect Element::getBoundingBox(const FrameInfo &frameInfo) {
    int offsetX{0};
    int offsetY{0};

    QString parent = getParent();
    while (!parent.isEmpty()) {
        Element *parentElement = scene->findElementById(parent);
        if (!parentElement) {
            qWarning() << "Parent element is null!!";
            break;
        }

        offsetX += parentElement->x.get(frameInfo);
        offsetY += parentElement->y.get(frameInfo);

        parent = parentElement->getParent();
    }

    QRect bbox = getRawBoundingBox(frameInfo);

    bbox.translate(offsetX, offsetY);

    return bbox;
}

void Element::addEffect(Effect *effect) {
    insertEffect(effect, effects.size());
}

void Element::insertEffect(Effect *effect, int index) {
    connect(effect, &Effect::propertyUpdated, this,
            [this](PropertyBase *property) { emit propertyUpdated(property); });
    connect(effect, &Effect::propertyIsAnimatingUpdated, this,
            [this](PropertyBase *property) {
                emit propertyIsAnimatingUpdated(property);
            });
    effects.insert(effects.begin() + index, effect);
    emit effectAdded(effect, index);
    emit effectListUpdated();
}

void Element::removeEffect(Effect *effect) {
    effects.erase(std::find(effects.begin(), effects.end(), effect));
    emit effectRemoved(effect);
    emit effectListUpdated();
    delete effect;
}

void Element::reorderEffect(Effect *effect, int newIndex) {
    int oldIndex = effects.indexOf(effect);
    if (newIndex == oldIndex)
        return;

    int toAddIndex = newIndex;
    if (toAddIndex > oldIndex) {
        toAddIndex--;
    }
    effects.removeOne(effect);
    effects.insert(toAddIndex, effect);

    emit effectListUpdated();
}

Effect *Element::getEffect(const QString &effectType, int nthEffect) {
    int count = 0;
    for (auto effect : effects) {
        if (effect->effectName() == effectType) {
            if (nthEffect == count) {
                return effect;
            }
            count += 1;
        }
    }
    return nullptr;
}

void Element::setEditMode(bool newMode) {
    if (newMode == editMode)
        return;

    editMode = newMode;
    emit editModeUpdated(newMode);
}

void Element::setVisible(bool newValue) {
    if (visible == newValue)
        return;

    visible = newValue;
    emit visibilityUpdated(newValue);
}

QJsonObject Element::serialize() {
    QJsonObject obj = Animatable::serialize();
    obj["id"] = id;
    obj["parentId"] = parentId;
    obj["elementType"] = typeName();
    obj["collapsed"] = collapsed;
    obj["visible"] = visible;
    obj["startFrame"] = startFrame;
    obj["durationFrames"] = durationFrames;
    QJsonArray effectsArray;
    for (auto effect : effects) {
        effectsArray.append(effect->serialize());
    }
    obj["effects"] = effectsArray;
    return obj;
}

void Element::deserialize(const QJsonObject &obj, int fileVersion) {
    Animatable::deserialize(obj, fileVersion);
    if (obj.contains("id")) {
        id = obj["id"].toString();
    }
    parentId = obj["parentId"].toString();
    collapsed = obj["collapsed"].toBool();
    visible = obj["visible"].toBool(true);
    if (obj.contains("startFrame") && obj.contains("durationFrames")) {
        startFrame = obj["startFrame"].toInt(0);
        durationFrames = obj["durationFrames"].toInt(1);
    }
    for (auto effectJson : obj["effects"].toArray()) {
        QJsonObject effectObject = effectJson.toObject();
        QString effectType = effectObject["effectType"].toString();
        Effect *effect{nullptr};

        for (const auto &effectInfo : effectList) {
            if (effectInfo.name == effectType) {
                effect = effectInfo.create();
                break;
            }
        }

        if (effect) {
            effect->deserialize(effectObject, fileVersion);
            addEffect(effect);
        } else {
            KMessageBox::error(nullptr, "Invalid effect " + effectType);
        }
    }
}

void Element::setParent(const QString &id) { parentId = id; }

bool Element::hasParent() const { return !parentId.isEmpty(); }

QString Element::getParent() const { return parentId; }

QList<Element *> Element::getChildren() const {
    QList<Element *> children;
    if (scene) {
        for (auto element : scene->elements) {
            if (element->getParent() == id) {
                children.append(element);
            }
        }
    }
    return children;
}

QList<Element *> Element::getDescendants() const {
    QList<Element *> children;
    if (scene) {
        for (auto element : scene->elements) {
            if (element->getParent() == id) {
                children.append(element);
                children.append(element->getDescendants());
            }
        }
    }
    return children;
}

bool Element::isDirectChild(Element *element) const {
    for (auto child : getChildren()) {
        if (child == element) {
            return true;
        }
    }

    return false;
}

bool Element::isAnyChild(Element *element) const {
    for (auto child : getChildren()) {
        if (child == element) {
            return true;
        }

        if (child->isAnyChild(element)) {
            return true;
        }
    }

    return false;
}

bool Element::isAnyParent(Element *element) const {
    if (!hasParent()) {
        return false;
    }

    Element *parentElement = scene->findElementById(getParent());
    if (parentElement == element)
        return true;

    return parentElement->isAnyParent(element);
}

Element::~Element() {
    for (auto effect : effects) {
        delete effect;
    }
}

bool ElementRender::hasParent() const { return !parentId.isEmpty(); }

QString ElementRender::getParent() const { return parentId; }

ElementRender::~ElementRender() {
    for (auto effect : effects) {
        delete effect;
    }
}
