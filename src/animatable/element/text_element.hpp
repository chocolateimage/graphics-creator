#pragma once
#include "element.hpp"
#include "render.hpp"
#include <freetype/freetype.h>
#include <hb-ft.h>
#include <hb.h>

class TextAnimator;
class TextElement;

class TextLayoutItem {
  public:
    // Starting from 0
    int line;
    // The points are aligned from the bottom
    QPoint startPoint;
    QPoint endPoint;
    QPoint selectionEndPoint;

    int height;
    double opacity{1};
    double strokeWidth{0};
    int fontSizeOffset{0};
    int advanced{0};
};

class TextLayout {
  public:
    QList<int> lineHeights{};
    QList<TextLayoutItem> items{};

    int width{0};
    int height{0};
};

class TextAnimatorSelectorRender : public AnimatableRender {
  public:
    enum Shape {
        Up = 0,
        Down = 1,
        Square = 2,
    };

    enum BasedOn {
        Characters = 0,
        Words = 1,
        Lines = 2,
    };

    PropertyRender<double> start{this};
    PropertyRender<double> end{this};
    PropertyRender<double> offset{this};
    PropertyRender<int> shape{this};
    PropertyRender<Easing> easing{this};
    PropertyRender<int> basedOn{this};

    double percent(int character, int totalCharacters, int word, int totalWords,
                   int line, int totalLines);
};

class TextAnimatorSelector : public Animatable, public ICollapsible {
  public:
    TextAnimatorSelector(TextAnimator *textAnimator);
    AnimatableRender *createClass() override;
    Property<double> start{this, "start", 0};
    Property<double> end{this, "end", 100};
    Property<double> offset{this, "offset", 0};
    Property<int> shape{this, "shape", 0};
    Property<Easing> easing{this, "easing", {""}};
    Property<int> basedOn{this, "basedOn", 0};

    TextAnimator *textAnimator;

    QString displayName() override;

    bool collapsed{false};
    bool isCollapsed() override;
    void setCollapsed(bool newValue) override;

    void _propertyUpdated(PropertyBase *property) override;
    void _propertyIsAnimatingUpdated(PropertyBase *property) override;
};

class TextAnimatorRender : public AnimatableRender {
  public:
    ~TextAnimatorRender();
    QList<TextAnimatorSelectorRender *> selectors;

    PropertyRender<double> x{this};
    PropertyRender<double> y{this};
    PropertyRender<double> opacity{this};
    PropertyRender<int> letterSpacing{this};
    PropertyRender<double> strokeWidth{this};
    PropertyRender<int> fontSize{this};
};

class TextAnimator : public Animatable, public ICollapsible {
  public:
    TextAnimator(TextElement *textElement);
    ~TextAnimator();
    AnimatableRender *createClass() override;
    AnimatableRender *toRender(const FrameInfo &frameInfo) override;
    QJsonObject serialize() override;
    void deserialize(const QJsonObject &obj, int fileVersion) override;
    TextElement *textElement;

    QString displayName() override;

    bool collapsed{false};
    bool isCollapsed() override;
    void setCollapsed(bool newValue) override;
    bool isDeletable() override;
    void deleteThis() override;

    QList<TextAnimatorSelector *> selectors;

    Property<double> x{this, "x", 0};
    Property<double> y{this, "y", 0};
    Property<double> opacity{this, "opacity", 0};
    Property<int> letterSpacing{this, "letterSpacing", 0};
    Property<double> strokeWidth{this, "strokeWidth", 0};
    Property<int> fontSize{this, "fontSize", 0};

    void _propertyUpdated(PropertyBase *property) override;
    void _propertyIsAnimatingUpdated(PropertyBase *property) override;
};

TextLayout layoutText(FontManager *fontManager, const TextSpans &spans,
                      int width,
                      const QList<TextAnimatorRender *> &textAnimators,
                      int alignment);

class TextElement : public Element {
  public:
    TextElement();
    virtual ~TextElement();

    TextSpan createDefaultTextSpan();

    FontManager *fontManager;
    AnimatableRender *createClass() override;
    QRect getRawBoundingBox(const FrameInfo &frameInfo) override;
    AnimatableRender *toRender(const FrameInfo &frameInfo) override;
    QList<TextAnimatorRender *> toRenderAnimators(const FrameInfo &frameInfo);
    QJsonObject serialize() override;
    void deserialize(const QJsonObject &obj, int fileVersion) override;

    TextLayout layTheTextOut(const FrameInfo &frameInfo);

    Property<TextSpans> text{this, "text", {}};
    Property<int> alignment{this, "alignment", 0};

    QList<TextAnimator *> textAnimators;

    QString const typeName() override { return "text"; }
    bool isEditable() const override { return true; }
};

class TextElementRender : public ElementRender {
  public:
    TextElementRender() : ElementRender() {}
    virtual ~TextElementRender();

    PropertyRender<TextSpans> text{this};
    PropertyRender<int> alignment{this};

    int spanCount{0};
    std::vector<hb_buffer_t *> hbBuffers;
    std::vector<FontInfo *> fontInfos;
    std::vector<FontInfo *> strokeFontInfos;

    std::vector<hb_glyph_info_t *> infos;
    std::vector<hb_glyph_position_t *> positions;
    std::vector<uint32_t> glyphCounts;

    TextLayout layout;
    QList<TextAnimatorRender *> textAnimators;

    int minX{INT_MAX};
    int minY{INT_MAX};
    int maxX{INT_MIN};
    int maxY{INT_MIN};

    void calculateSize();

    void prepare() override;
    Rect getRenderBox() override;
    bool render(uint32_t *target) override;
    void renderGlyph(uint32_t *target, FT_BitmapGlyph glyph, int x, int y,
                     Rect &rect, Brush &brush, double opacity);
};
