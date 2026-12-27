#pragma once
#include "variant.hpp"
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

template <typename T> inline QJsonValue serializeAnyValue(const T &value) {
    return value;
}

template <> inline QJsonValue serializeAnyValue(const Color &value) {
    QJsonObject obj;
    if (value.r != 255)
        obj["r"] = value.r;
    if (value.g != 255)
        obj["g"] = value.g;
    if (value.b != 255)
        obj["b"] = value.b;
    if (value.a != 255)
        obj["a"] = value.a;
    return obj;
}

template <> inline QJsonValue serializeAnyValue(const Brush &value) {
    QJsonObject obj;
    if (value.brushType != Brush::Type::SingleColor) {
        obj["type"] = value.brushType;
    }
    if (value.angle != 0) {
        obj["angle"] = value.angle;
    }
    obj["color1"] = serializeAnyValue(value.color1);
    obj["color2"] = serializeAnyValue(value.color2);
    if (value.size != 1) {
        obj["size"] = value.size;
    }
    return obj;
}

template <> inline QJsonValue serializeAnyValue(const Vector2DInt &value) {
    QJsonObject obj;
    obj["x"] = value.x;
    obj["y"] = value.y;
    return obj;
}

template <> inline QJsonValue serializeAnyValue(const Rect &value) {
    QJsonObject obj;
    obj["x"] = value.x;
    obj["y"] = value.y;
    obj["w"] = value.w;
    obj["h"] = value.h;
    return obj;
}

template <> inline QJsonValue serializeAnyValue(const std::string &value) {
    return QString::fromStdString(value);
}

template <> inline QJsonValue serializeAnyValue(const Font &value) {
    QJsonObject obj;
    if (value.pattern.empty()) {
        obj["displayName"] = serializeAnyValue(value.displayName);
        obj["index"] = value.index;
        obj["path"] = serializeAnyValue(value.path);
    } else {
        obj["p"] = serializeAnyValue(value.pattern);
    }
    return obj;
}

template <> inline QJsonValue serializeAnyValue(const Easing &value) {
    QJsonObject obj;
    obj["easingCurve"] = serializeAnyValue(value.easingCurve);
    return obj;
}

template <> inline QJsonValue serializeAnyValue(const TextSpans &value) {
    QJsonObject obj;
    QJsonArray spansArray;
    QList<QString> patternList;
    int index = 0;
    for (const auto &span : value.spans) {
        const auto &lastSpan = value.spans[std::max(0, index - 1)];
        bool mustDefine = index == 0;

        QJsonObject spanObj;
        if (mustDefine || lastSpan.text != span.text) {
            spanObj["t"] = span.text;
        }
        if (mustDefine || lastSpan.stroke != span.stroke) {
            spanObj["st"] = serializeAnyValue(span.stroke);
        }
        if (span.strokeWidth != 0) {
            spanObj["sw"] = span.strokeWidth;
        }
        if (mustDefine || lastSpan.strokeLineJoin != span.strokeLineJoin) {
            spanObj["sl"] = (int)span.strokeLineJoin;
        }
        if (mustDefine || lastSpan.fill != span.fill) {
            spanObj["f"] = serializeAnyValue(span.fill);
        }
        if (span.font.pattern.empty()) {
            spanObj["fo"] = serializeAnyValue(span.font);
        } else {
            QString pattern = QString::fromStdString(span.font.pattern);
            if (!patternList.contains(pattern)) {
                patternList.append(pattern);
            }
            int patternIndex = patternList.indexOf(pattern);
            if (patternIndex != 0) {
                spanObj["fo"] = patternIndex;
            }
        }
        if (mustDefine || lastSpan.fontSize != span.fontSize) {
            spanObj["s"] = span.fontSize;
        }
        if (!span.antialiased) {
            spanObj["aa"] = span.antialiased;
        }
        if (span.newLine) {
            spanObj["nl"] = span.newLine;
        }
        spansArray.append(spanObj);
        index++;
    }
    obj["spans"] = spansArray;
    if (!patternList.isEmpty()) {
        QJsonArray patternArray;
        for (const auto &pattern : patternList) {
            QJsonObject fontObj;
            fontObj["p"] = pattern;
            patternArray.append(fontObj);
        }
        obj["p"] = patternArray;
    }
    return obj;
}

template <> inline QJsonValue serializeAnyValue(const Vector2DFloat &value) {
    QJsonArray array;
    array << value.x;
    array << value.y;
    return array;
}

template <> inline QJsonValue serializeAnyValue(const ElementSelection &value) {
    QJsonObject obj;
    obj["elementId"] = value.elementId;
    obj["frameType"] = value.frameType;
    return obj;
}

template <> inline QJsonValue serializeAnyValue(const Path &value) {
    QJsonObject obj;
    obj["closed"] = value.closed;
    QJsonArray pointsArray;
    for (const auto &point : value.points) {
        QJsonObject pointObj;
        pointObj["x"] = point.x;
        pointObj["y"] = point.y;
        pointObj["controlX1"] = point.controlX1;
        pointObj["controlY1"] = point.controlY1;
        pointObj["controlX2"] = point.controlX2;
        pointObj["controlY2"] = point.controlY2;
        pointsArray.append(pointObj);
    }
    obj["points"] = pointsArray;
    return obj;
}

template <typename T> inline T deserializeAnyValue(const QJsonValue &value) {
    return value;
}

template <> inline int deserializeAnyValue(const QJsonValue &value) {
    return value.toInt();
}

template <> inline double deserializeAnyValue(const QJsonValue &value) {
    return value.toDouble();
}

template <> inline bool deserializeAnyValue(const QJsonValue &value) {
    return value.toBool();
}

template <> inline std::string deserializeAnyValue(const QJsonValue &value) {
    return value.toString().toStdString();
}

template <> inline Vector2DInt deserializeAnyValue(const QJsonValue &value) {
    QJsonArray array = value.toArray();
    return {array[0].toInt(), array[1].toInt()};
}

template <> inline Vector2DFloat deserializeAnyValue(const QJsonValue &value) {
    QJsonArray array = value.toArray();
    return {(float)array[0].toDouble(), (float)array[1].toDouble()};
}

template <> inline Color deserializeAnyValue(const QJsonValue &value) {
    QJsonObject obj = value.toObject();
    return Color{.r = obj["r"].toInt(255),
                 .g = obj["g"].toInt(255),
                 .b = obj["b"].toInt(255),
                 .a = obj["a"].toInt(255)};
}

template <> inline Brush deserializeAnyValue(const QJsonValue &value) {
    QJsonObject obj = value.toObject();
    return Brush{.brushType = (Brush::Type)obj["type"].toInt(0),
                 .color1 = deserializeAnyValue<Color>(obj["color1"]),
                 .color2 = deserializeAnyValue<Color>(obj["color2"]),
                 .angle = obj["angle"].toDouble(0),
                 .size = obj["size"].toDouble(1)};
}

template <> inline Easing deserializeAnyValue(const QJsonValue &value) {
    return Easing{.easingCurve =
                      value.toObject()["easingCurve"].toString().toStdString()};
}

template <> inline Font deserializeAnyValue(const QJsonValue &value) {
    QJsonObject obj = value.toObject();
    if (obj.contains("p")) {
        std::string path = obj["p"].toString().toStdString();
        return Font::fromPattern(path);
    } else {
        return Font{.path = obj["path"].toString().toStdString(),
                    .index = obj["index"].toInt(),
                    .displayName = obj["displayName"].toString().toStdString(),
                    .pattern = ""};
    }
}

template <> inline TextSpans deserializeAnyValue(const QJsonValue &value) {
    TextSpans spans{};
    QList<Font> fonts;
    for (const auto &fontValue : value["p"].toArray()) {
        fonts.append(deserializeAnyValue<Font>(fontValue));
    }

    int index = 0;
    for (const auto &spanValue : value["spans"].toArray()) {
        QJsonObject spanObj = spanValue.toObject();
        TextSpan span{};
        TextSpan *lastSpan = index > 0 ? &spans.spans[index - 1] : &span;
        if (spanObj.contains("t")) {
            span.text = spanObj["t"].toString();
        } else {
            span.text = lastSpan->text;
        }
        if (spanObj.contains("st")) {
            span.stroke = deserializeAnyValue<Brush>(spanObj["st"]);
        } else {
            span.stroke = lastSpan->stroke;
        }
        span.strokeWidth = spanObj["sw"].toDouble(0);
        if (spanObj.contains("sl")) {
            span.strokeLineJoin = (FT_Stroker_LineJoin)spanObj["sl"].toInt();
        } else {
            span.strokeLineJoin = lastSpan->strokeLineJoin;
        }
        if (spanObj.contains("f")) {
            span.fill = deserializeAnyValue<Brush>(spanObj["f"]);
        } else {
            span.fill = lastSpan->fill;
        }
        if (spanObj["fo"].isObject()) {
            span.font = deserializeAnyValue<Font>(spanObj["fo"]);
        } else {
            span.font = fonts[spanObj["fo"].toInt(0)];
        }
        if (spanObj.contains("s")) {
            span.fontSize = spanObj["s"].toInt();
        } else {
            span.fontSize = lastSpan->fontSize;
        }
        if (span.fontSize <= 0) {
            span.fontSize = 1;
        }
        span.antialiased = spanObj["aa"].toBool(true);
        span.newLine = spanObj["nl"].toBool(false);
        spans.spans.append(span);
        index++;
    }
    return spans;
}

template <>
inline ElementSelection deserializeAnyValue(const QJsonValue &value) {
    QJsonObject obj = value.toObject();
    ElementSelection elementSelection;
    elementSelection.elementId = obj["elementId"].toString();
    elementSelection.frameType =
        (ElementSelection::FrameType)obj["frameType"].toInt();
    return elementSelection;
}

template <> inline Path deserializeAnyValue(const QJsonValue &value) {
    Path path;
    path.closed = value["closed"].toBool();
    for (const auto &pointValue : value["points"].toArray()) {
        QJsonObject pointObj = pointValue.toObject();
        PathPoint pathPoint;
        pathPoint.x = pointObj["x"].toInt();
        pathPoint.y = pointObj["y"].toInt();
        pathPoint.controlX1 = pointObj["controlX1"].toInt();
        pathPoint.controlY1 = pointObj["controlY1"].toInt();
        pathPoint.controlX2 = pointObj["controlX2"].toInt();
        pathPoint.controlY2 = pointObj["controlY2"].toInt();
        path.points.append(pathPoint);
    }
    return path;
}
