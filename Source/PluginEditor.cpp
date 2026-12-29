#include "PluginEditor.h"

#include <cmath>
#include <functional>

#if FR1_HAS_RACK_BG
  #include "RackAssets.h"
#endif

// Overlay de depuracion: contornos y coordenadas de cada control sobre rack_bg.png.
// Cambia a 0 para desactivarlo (tambien se puede definir FR1_LAYOUT_DEBUG=0 al compilar).
#ifndef FR1_LAYOUT_DEBUG
  #define FR1_LAYOUT_DEBUG 1
#endif

namespace
{
constexpr int kEditorWidth    = 1100;
constexpr int kRackPadX       = 30;
constexpr int kRackPadY       = 14;
constexpr int kLeftPanelWidth = 150;

constexpr bool kShowLayoutDebug = (FR1_LAYOUT_DEBUG != 0);

using APVTS = juce::AudioProcessorValueTreeState;

inline juce::Font makeFont (float height)
{
    return juce::Font (juce::FontOptions (height));
}

inline juce::Font makeBoldFont (float height)
{
    return juce::Font (juce::FontOptions (height).withStyle ("Bold"));
}

template <typename T, size_t N>
constexpr int countOf (const T (&)[N]) noexcept { return static_cast<int> (N); }

//==============================================================================
/** Bandas verticales de cada módulo dentro de rack_bg.png, como fracción de la altura total.
    Orden: cabecera, NF-73, DISCOMP, GATE, EQ-10, FA-76, DMHB, TIME FX.
    Medidas sobre la referencia RACK_DEMO1 (1536x1024). Si rack_bg.png tiene otra
    composición, solo hay que cambiar esta tabla. */
struct Band { float y0, y1; };
constexpr Band kRackBands[] =
{
    { 0.0078f, 0.0703f },   // cabecera: IN / BYPASS / PRESETS / TRIM
    { 0.0742f, 0.1992f },   // NF-73
    { 0.2031f, 0.3262f },   // DISCOMP
    { 0.3281f, 0.4414f },   // GATE
    { 0.4453f, 0.5527f },   // EQ-10
    { 0.5547f, 0.6777f },   // FA-76
    { 0.6816f, 0.7949f },   // DMHB
    { 0.7988f, 0.9707f },   // TIME FX
};
constexpr int kNumRackBands = static_cast<int> (sizeof (kRackBands) / sizeof (kRackBands[0]));

//==============================================================================
/** Posición absoluta de un control sobre rack_bg.png: x, y, w, h como fracción de
    getLocalBounds() del editor. El nombre debe coincidir con el caption del control.
    Si `centre` es true, el control es cuadrado (lado = min(w, h)) y se centra en la caja;
    úsalo en knobs para que queden exactamente en el centro de su hueco. */
struct NormRect
{
    const char* name;
    float x, y, w, h;
    bool centre = false;
};

// Cabecera: IN / BYPASS / PRESETS / TRIM
constexpr NormRect kHeaderControls[] =
{
    { "IN",      0.304f, 0.016f, 0.095f, 0.044f },
    { "BYPASS",  0.442f, 0.016f, 0.095f, 0.044f },
    { "PRESETS", 0.568f, 0.016f, 0.100f, 0.044f },
    { "TRIM",    0.855f, 0.008f, 0.055f, 0.048f, true },
};

// NF-73 (ON/OFF es el interruptor del módulo, en el panel izquierdo)
constexpr NormRect kNf73Controls[] =
{
    { "ON/OFF",   0.035f, 0.102f, 0.056f, 0.062f },
    { "VU",       0.167f, 0.082f, 0.132f, 0.095f },
    { "MIC/LINE", 0.320f, 0.082f, 0.050f, 0.085f },
    { "GAIN",     0.425f, 0.078f, 0.085f, 0.095f, true },
    { "HF",       0.545f, 0.082f, 0.068f, 0.085f, true },
    { "MF",       0.635f, 0.082f, 0.068f, 0.085f, true },
    { "LF",       0.725f, 0.082f, 0.068f, 0.085f, true },
    { "HPF",      0.815f, 0.082f, 0.068f, 0.085f },
    { "PHASE",    0.905f, 0.076f, 0.040f, 0.035f },
    { "EQL",      0.905f, 0.125f, 0.040f, 0.035f },
};

//==============================================================================
/** Knob o fader vertical. Con `minimal` (hay rack_bg.png) no dibuja su etiqueta ni
    su lectura numérica, que ya vienen en la imagen; el control sigue activo. */
class KnobCell : public juce::Component
{
public:
    KnobCell (APVTS& apvts, const char* paramId, const juce::String& caption,
              juce::Colour accent, bool vertical, bool minimal,
              bool showValue = false, const juce::String& suffix = {})
        : slider (vertical ? juce::Slider::LinearVertical : juce::Slider::RotaryHorizontalVerticalDrag,
                  juce::Slider::NoTextBox),
          label ({}, caption)
    {
        // Lectura numérica (TRIM): solo sin imagen, para no pisar el texto del rack_bg.png.
        if (showValue && ! minimal)
        {
            slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 14);
            slider.setTextBoxIsEditable (false);
            slider.textFromValueFunction = [suffix] (double v)
            {
                if (std::abs (v) < 0.05) v = 0.0;   // evita "-0.0" y decimales largos
                return juce::String (v, 1) + suffix;
            };
            slider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
            slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::black.withAlpha (0.4f));
            slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        }

        slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        slider.setColour (juce::Slider::thumbColourId, accent);
        attachment = std::make_unique<APVTS::SliderAttachment> (apvts, paramId, slider);

        addAndMakeVisible (slider);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (makeFont (10.5f));
        label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.9f));
        label.setVisible (! minimal);
        addAndMakeVisible (label);
    }

    void resized() override
    {
        auto a = getLocalBounds();
        if (label.isVisible())
            label.setBounds (a.removeFromBottom (16));
        slider.setBounds (a.reduced (2));
    }

private:
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

//==============================================================================
/** Interruptor con LED. Con `minimal` solo queda el LED interactivo (sin marco ni texto). */
class ToggleCell : public juce::Component
{
public:
    ToggleCell (APVTS& apvts, const char* paramId, const juce::String& caption, bool minimal)
    {
        button.setButtonText (caption);
        button.getProperties().set ("minimal", minimal);
        attachment = std::make_unique<APVTS::ButtonAttachment> (apvts, paramId, button);
        addAndMakeVisible (button);
    }

    void resized() override { button.setBounds (getLocalBounds()); }

private:
    juce::ToggleButton button;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

//==============================================================================
/** Selector (HPF, RATIO, REV TYPE). Ocupa el ancho de su celda, sin invadir vecinos.
    Con `minimal` no dibuja su etiqueta; el valor seleccionado sigue visible. */
class ComboCell : public juce::Component
{
public:
    ComboCell (APVTS& apvts, const char* paramId, const juce::String& caption,
               const juce::StringArray& items, bool minimal)
        : label ({}, caption)
    {
        combo.addItemList (items, 1);
        combo.setJustificationType (juce::Justification::centred);
        attachment = std::make_unique<APVTS::ComboBoxAttachment> (apvts, paramId, combo);

        addAndMakeVisible (combo);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (makeFont (10.5f));
        label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.9f));
        label.setVisible (! minimal);
        addAndMakeVisible (label);
    }

    void resized() override
    {
        auto a = getLocalBounds();
        if (label.isVisible())
            label.setBounds (a.removeFromBottom (16));
        combo.setBounds (a.withSizeKeepingCentre (a.getWidth() - 8, 24));
    }

private:
    juce::ComboBox combo;
    juce::Label label;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

//==============================================================================
/** Botón PRESETS. Por ahora ofrece Init (restablece todos los parámetros).
    Con `minimal` se vuelve transparente y sin texto: el rotúlo "PRESETS" ya está en la imagen. */
class PresetsCell : public juce::Component
{
public:
    PresetsCell (FR1VocalRackProcessor& p, bool minimal) : processor (p)
    {
        button.setButtonText (minimal ? juce::String() : juce::String ("PRESETS"));
        if (minimal)
        {
            button.setColour (juce::TextButton::buttonColourId,   juce::Colours::transparentBlack);
            button.setColour (juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
        }
        button.onClick = [this] { showMenu(); };
        addAndMakeVisible (button);
    }

    void resized() override
    {
        button.setBounds (getLocalBounds().withSizeKeepingCentre (getWidth() - 6, 30));
    }

private:
    void showMenu()
    {
        juce::PopupMenu m;
        m.addItem (1, "Init (restablecer todo)");
        m.addItem (2, "Factory presets: pendiente", false);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&button),
                         [this] (int result) { if (result == 1) resetAll(); });
    }

    void resetAll()
    {
        for (auto* prm : processor.getParameters())
            prm->setValueNotifyingHost (prm->getDefaultValue());
    }

    FR1VocalRackProcessor& processor;
    juce::TextButton button;
};

//==============================================================================
/** Medidores dinámicos. Con `minimal` solo se dibuja la capa dinámica (aguja, LEDs, barra);
    el recuadro, la escala y los textos estáticos vienen de rack_bg.png. */
class MeterCell : public juce::Component, private juce::Timer
{
public:
    enum class Kind { VU, GrLeds, GrBar };

    MeterCell (Kind k, std::function<float()> valueSource, juce::String cap, bool minimalMode)
        : kind (k), source (std::move (valueSource)), caption (std::move (cap)), minimal (minimalMode)
    {
        setInterceptsMouseClicks (false, false);
        startTimerHz (30);
    }

    ~MeterCell() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().withTrimmedBottom (16.0f).reduced (3.0f, 4.0f);
        const float v = source();

        switch (kind)
        {
            case Kind::VU:     paintVu (g, area, v, minimal);  break;
            case Kind::GrLeds: paintLeds (g, area, v);         break;
            case Kind::GrBar:  paintBar (g, area, v);          break;
        }

        if (! minimal)
        {
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.setFont (makeFont (10.5f));
            g.drawFittedText (caption, getLocalBounds().removeFromBottom (16),
                              juce::Justification::centred, 1);
        }
    }

private:
    void timerCallback() override { repaint(); }

    // Mapeo dB VU -> ángulo de la aguja: -20 VU a la izquierda, +3 VU a la derecha.
    static float angleFor (float vu)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (vu + 20.0f) / 23.0f);
        return -0.55f + t * 1.1f;
    }

    static void paintVu (juce::Graphics& g, juce::Rectangle<float> a, float db, bool minimalMode)
    {
        const float R = a.getHeight() * 1.3f;
        const juce::Point<float> pivot (a.getCentreX(), a.getBottom() + a.getHeight() * 0.9f);
        auto pointAt = [&] (float ang, float rad)
        {
            return pivot + juce::Point<float> (std::sin (ang), -std::cos (ang)) * rad;
        };

        if (! minimalMode)
        {
            g.setColour (juce::Colour (0xffeadcb5));
            g.fillRoundedRectangle (a, 6.0f);
            g.setColour (juce::Colours::black);
            g.drawRoundedRectangle (a, 6.0f, 1.5f);

            struct Mark { float vu; bool major; };
            static constexpr Mark marks[] = { { -20.0f, true }, { -10.0f, true }, { -7.0f, false },
                                              { -5.0f, false }, { -3.0f, false }, { 0.0f, true },
                                              { 3.0f, true } };
            g.setFont (makeFont (8.5f));
            for (const auto& m : marks)
            {
                const float ang = angleFor (m.vu);
                g.setColour (m.vu > 0.0f ? juce::Colour (0xffc0392b) : juce::Colours::black);
                g.drawLine (juce::Line<float> (pointAt (ang, R * 0.84f),
                                               pointAt (ang, R * (m.major ? 0.97f : 0.92f))),
                            m.major ? 1.4f : 0.8f);

                if (m.major)
                {
                    const juce::String lbl = (m.vu > 0.0f ? "+" : "") + juce::String ((int) m.vu);
                    g.drawText (lbl, juce::Rectangle<float> (18.0f, 10.0f).withCentre (pointAt (ang, R * 0.68f)),
                                juce::Justification::centred, false);
                }
            }

            g.setFont (makeFont (10.0f));
            g.drawText ("VU", a.withTrimmedTop (a.getHeight() * 0.80f), juce::Justification::centred, false);
        }

        // Aguja móvil (siempre visible)
        const float ang = angleFor (db);
        g.setColour (juce::Colours::black);
        g.drawLine (juce::Line<float> (pivot, pointAt (ang, R * 0.95f)), 1.8f);
    }

    static void paintLeds (juce::Graphics& g, juce::Rectangle<float> a, float gr)
    {
        const int lit = juce::jlimit (0, 10, juce::roundToInt (-gr / 2.0f));
        const float slot = a.getWidth() / 10.0f;

        for (int i = 0; i < 10; ++i)
        {
            const juce::Colour c = i < 5 ? juce::Colour (0xff45d483)
                                 : (i < 8 ? juce::Colour (0xffffd34d) : juce::Colour (0xffff4d4d));
            const juce::Rectangle<float> led (a.getX() + (float) i * slot + 2.0f,
                                              a.getCentreY() - 6.0f, slot - 4.0f, 12.0f);
            g.setColour (i < lit ? c : c.withAlpha (0.12f));
            g.fillEllipse (led);
        }
    }

    static void paintBar (juce::Graphics& g, juce::Rectangle<float> a, float gr)
    {
        const int lit = juce::jlimit (0, 10, juce::roundToInt (-gr / 36.0f * 10.0f));
        const float seg = a.getHeight() / 10.0f;

        for (int i = 0; i < 10; ++i)
        {
            const juce::Rectangle<float> r (a.getX() + 6.0f,
                                            a.getBottom() - (float) (i + 1) * seg + 1.0f,
                                            a.getWidth() - 12.0f, seg - 2.0f);
            g.setColour (i < lit ? juce::Colour (0xff45d483) : juce::Colour (0xff1d2a22));
            g.fillRect (r);
        }
    }

    Kind kind;
    std::function<float()> source;
    juce::String caption;
    bool minimal;
};

//==============================================================================
/** Describe una celda de una franja del rack. */
struct CellSpec
{
    using Getter = float (FR1VocalRackProcessor::*)() const noexcept;
    enum class Kind { Knob, VFader, Combo, Toggle, Presets, VU, GrLeds, GrBar };

    Kind kind = Kind::Knob;
    const char* paramId = nullptr;
    juce::String caption;
    float weight = 1.0f;
    juce::Colour colour;                        // transparente = color de la franja
    const juce::StringArray* items = nullptr;
    Getter getter = nullptr;
    bool showValue = false;
    juce::String suffix;
};

CellSpec makeParamCell (CellSpec::Kind k, fr1::P p, const juce::String& cap, float w,
                        juce::Colour c = {})
{
    CellSpec s;
    s.kind = k;
    s.paramId = fr1::pid (p);
    s.caption = cap;
    s.weight = w;
    s.colour = c;
    return s;
}

CellSpec knobSpec (fr1::P p, const juce::String& cap, float w = 1.0f, juce::Colour c = {})
{
    return makeParamCell (CellSpec::Kind::Knob, p, cap, w, c);
}

CellSpec valueKnobSpec (fr1::P p, const juce::String& cap, const juce::String& suffix,
                        float w = 1.0f, juce::Colour c = {})
{
    auto s = makeParamCell (CellSpec::Kind::Knob, p, cap, w, c);
    s.showValue = true;
    s.suffix = suffix;
    return s;
}

CellSpec faderSpec (fr1::P p, const juce::String& cap)
{
    return makeParamCell (CellSpec::Kind::VFader, p, cap, 1.0f);
}

CellSpec toggleSpec (fr1::P p, const juce::String& cap, float w = 1.0f)
{
    return makeParamCell (CellSpec::Kind::Toggle, p, cap, w);
}

CellSpec comboSpec (fr1::P p, const juce::String& cap, const juce::StringArray& items, float w = 1.0f)
{
    auto s = makeParamCell (CellSpec::Kind::Combo, p, cap, w);
    s.items = &items;
    return s;
}

CellSpec presetsSpec (float w = 1.0f)
{
    CellSpec s;
    s.kind = CellSpec::Kind::Presets;
    s.weight = w;
    return s;
}

CellSpec meterSpec (CellSpec::Kind k, const juce::String& cap, CellSpec::Getter g, float w = 1.0f)
{
    CellSpec s;
    s.kind = k;
    s.caption = cap;
    s.weight = w;
    s.getter = g;
    return s;
}

} // namespace

//==============================================================================
/** Una franja del rack. Con rack_bg.png (style.transparent) no dibuja fondo, sombra,
    título ni subtítulo: solo los controles interactivos y las capas dinámicas.
    Si `placed` está definido, sus controles se colocan con la tabla de posiciones absolutas. */
class FR1RackRow : public juce::Component
{
public:
    struct Style
    {
        juce::String title, subtitle;
        juce::Colour background, accent, text;
        int leftWidth = kLeftPanelWidth;
        int height = 110;
        const char* onParamId = nullptr;
        bool transparent = false;   // true = rack_bg.png pone el fondo y los textos
        const NormRect* placed = nullptr;   // tabla de posiciones absolutas (opcional)
        int placedCount = 0;
    };

    FR1RackRow (FR1VocalRackProcessor& proc, Style st, std::vector<CellSpec> specs)
        : processor (proc), style (std::move (st))
    {
        setOpaque (false);
        setComponentID (style.title);   // nombre para el overlay de depuración

        if (style.onParamId != nullptr)
        {
            onToggle = std::make_unique<ToggleCell> (processor.apvts, style.onParamId, "ON/OFF",
                                                     style.transparent);
            onToggle->setComponentID ("ON/OFF");
            addAndMakeVisible (*onToggle);
        }

        for (const auto& s : specs)
            addCell (s);
    }

    int getPreferredHeight() const noexcept { return style.height; }

    void paint (juce::Graphics& g) override
    {
        if (style.transparent)
            return;   // todo el fondo y los textos vienen de rack_bg.png

        auto b = getLocalBounds().toFloat();   // no const: removeFromBottom modifica
        g.fillAll (style.background);

        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRect (b.removeFromBottom (2.0f));

        const int x = style.onParamId != nullptr ? 74 : 14;
        const int w = style.leftWidth - x - 6;
        const int h = getHeight();

        g.setColour (style.text);
        g.setFont (makeBoldFont (style.title.length() > 9 ? 17.0f : 22.0f));
        g.drawFittedText (style.title, juce::Rectangle<int> (x, 0, w, h / 2 + 4),
                          juce::Justification::bottomLeft, 1);

        g.setFont (makeFont (10.5f));
        g.setColour (style.text.withAlpha (0.75f));
        g.drawFittedText (style.subtitle, juce::Rectangle<int> (x, h / 2 + 6, w, h / 2 - 8),
                          juce::Justification::topLeft, 2);
    }

    void resized() override
    {
        // Posiciones absolutas (cabecera y NF-73) con imagen: x, y, w, h relativos al editor.
        if (style.transparent && style.placed != nullptr)
        {
            if (auto* parent = getParentComponent())
                layoutAbsolute (parent->getLocalBounds());
            return;
        }

        auto area = getLocalBounds().withTrimmedLeft (style.leftWidth);

        if (onToggle != nullptr)
            onToggle->setBounds (8, (getHeight() - 50) / 2, 62, 50);

        float total = 0.0f;
        for (const auto& c : cells)
            total += c.weight;

        for (size_t i = 0; i < cells.size(); ++i)
        {
            const bool last = (i + 1 == cells.size());
            const int w = last ? area.getWidth()
                               : juce::roundToInt ((float) area.getWidth() * cells[i].weight / total);
            cells[i].comp->setBounds (area.removeFromLeft (w).reduced (4, 6));
        }
    }

private:
    struct CellItem
    {
        std::unique_ptr<juce::Component> comp;
        float weight;
    };

    /** Busca un control de esta fila por su componentID (= caption). */
    juce::Component* findControl (const juce::String& name)
    {
        if (onToggle != nullptr && onToggle->getComponentID() == name)
            return onToggle.get();

        for (auto& c : cells)
            if (c.comp->getComponentID() == name)
                return c.comp.get();

        return nullptr;
    }

    /** Coloca cada control de la tabla en coordenadas del editor (parentArea)
        convertidas a coordenadas de esta fila. Con `centre`, el control es cuadrado y
        queda centrado en su caja normalizada. */
    void layoutAbsolute (juce::Rectangle<int> parentArea)
    {
        const float W = (float) parentArea.getWidth();
        const float H = (float) parentArea.getHeight();
        const juce::Point<int> origin = getPosition();

        for (int i = 0; i < style.placedCount; ++i)
        {
            const NormRect& p = style.placed[i];
            if (auto* comp = findControl (juce::String (p.name)))
            {
                float x = p.x * W, y = p.y * H, w = p.w * W, h = p.h * H;

                if (p.centre)
                {
                    const float side = juce::jmin (w, h);
                    x += (w - side) * 0.5f;
                    y += (h - side) * 0.5f;
                    w = side;
                    h = side;
                }

                comp->setBounds (juce::roundToInt (x) - origin.x,
                                 juce::roundToInt (y) - origin.y,
                                 juce::roundToInt (w),
                                 juce::roundToInt (h));
                comp->setVisible (true);
            }
        }
    }

    void addCell (const CellSpec& s)
    {
        using K = CellSpec::Kind;
        const juce::Colour accent = s.colour.isTransparent() ? style.accent : s.colour;
        auto& apvts = processor.apvts;
        const bool minimal = style.transparent;

        std::unique_ptr<juce::Component> c;

        switch (s.kind)
        {
            case K::Knob:    c = std::make_unique<KnobCell>   (apvts, s.paramId, s.caption, accent, false,
                                                               minimal, s.showValue, s.suffix); break;
            case K::VFader:  c = std::make_unique<KnobCell>   (apvts, s.paramId, s.caption, accent, true, minimal); break;
            case K::Combo:   c = std::make_unique<ComboCell>  (apvts, s.paramId, s.caption, *s.items, minimal); break;
            case K::Toggle:  c = std::make_unique<ToggleCell> (apvts, s.paramId, s.caption, minimal);        break;
            case K::Presets: c = std::make_unique<PresetsCell> (processor, minimal);                        break;
            case K::VU:      c = std::make_unique<MeterCell> (MeterCell::Kind::VU,     sourceOf (s.getter), s.caption, minimal); break;
            case K::GrLeds:  c = std::make_unique<MeterCell> (MeterCell::Kind::GrLeds, sourceOf (s.getter), s.caption, minimal); break;
            case K::GrBar:   c = std::make_unique<MeterCell> (MeterCell::Kind::GrBar,  sourceOf (s.getter), s.caption, minimal); break;
        }

        c->setComponentID (s.kind == K::Presets ? juce::String ("PRESETS") : s.caption);
        addAndMakeVisible (*c);
        cells.push_back ({ std::move (c), s.weight });
    }

    std::function<float()> sourceOf (CellSpec::Getter g)
    {
        FR1VocalRackProcessor& p = processor;
        return [&p, g] { return (p.*g)(); };
    }

    FR1VocalRackProcessor& processor;
    Style style;
    std::unique_ptr<ToggleCell> onToggle;
    std::vector<CellItem> cells;
};

//==============================================================================
FR1RackLookAndFeel::FR1RackLookAndFeel()
{
    setColour (juce::TextButton::buttonColourId,    juce::Colour (0xff2b2b2b));
    setColour (juce::TextButton::textColourOffId,   juce::Colour (0xffe0e0e0));
    setColour (juce::ComboBox::backgroundColourId,  juce::Colour (0xff101010));
    setColour (juce::ComboBox::textColourId,        juce::Colours::white);
    setColour (juce::ComboBox::outlineColourId,     juce::Colour (0xff666666));
    setColour (juce::ComboBox::arrowColourId,       juce::Colour (0xffcccccc));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1a1a1a));
    setColour (juce::PopupMenu::textColourId,       juce::Colours::white);
}

void FR1RackLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                           float pos, float startAngle, float endAngle,
                                           juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float d = juce::jmin (bounds.getWidth(), bounds.getHeight()) - 6.0f;
    const float r = d * 0.5f;
    const auto  c = bounds.getCentre();
    const auto  accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const float ang = startAngle + pos * (endAngle - startAngle);

    // Sombra
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (c.x - r - 1.0f, c.y - r + 2.5f, d + 2.0f, d + 2.0f);

    // Cuerpo metálico
    juce::ColourGradient grad (juce::Colour (0xffeeeeee), c.x - r, c.y - r,
                               juce::Colour (0xff3c3c3c), c.x + r, c.y + r, true);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - r, c.y - r, d, d);

    // Escala y arco de valor
    const float arcR = r + 3.0f;
    juce::Path track, value;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, ang, true);

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.strokePath (track, juce::PathStrokeType (2.0f));
    g.setColour (accent);
    g.strokePath (value, juce::PathStrokeType (2.5f));

    // Indicador
    juce::Path needle;
    needle.addRoundedRectangle (-1.2f, -r * 0.85f, 2.4f, r * 0.5f, 1.0f);
    needle.applyTransform (juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    g.setColour (juce::Colours::white);
    g.fillPath (needle);
}

void FR1RackLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h,
                                           float pos, float minPos, float maxPos,
                                           juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearVertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, slider);
        return;
    }

    const float cx = (float) x + (float) w * 0.5f;

    // Ranura
    g.setColour (juce::Colour (0xff050505));
    g.fillRoundedRectangle (cx - 2.0f, (float) y, 4.0f, (float) h, 2.0f);

    // Marcas de escala
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    for (int k = 0; k <= 4; ++k)
    {
        const float ty = (float) y + (float) h * (float) k / 4.0f;
        g.drawHorizontalLine ((int) ty, cx - (float) w * 0.3f, cx + (float) w * 0.3f);
    }

    // Capuchón
    const juce::Rectangle<float> cap (cx - (float) w * 0.36f, pos - 7.0f, (float) w * 0.72f, 14.0f);
    g.setColour (juce::Colour (0xffd8d8d8));
    g.fillRoundedRectangle (cap, 2.5f);
    g.setColour (slider.findColour (juce::Slider::thumbColourId));
    g.fillRect (cap.withSizeKeepingCentre (cap.getWidth(), 2.0f));
}

void FR1RackLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool, bool)
{
    const bool minimal = (bool) button.getProperties().getWithDefault ("minimal", false);
    const auto area = button.getLocalBounds().toFloat();
    const auto led  = juce::Rectangle<float> (0.0f, 0.0f, 20.0f, 20.0f)
                          .withCentre ({ area.getCentreX(), area.getY() + 12.0f });
    const bool on = button.getToggleState();

    // Con rack_bg.png solo se dibuja el LED (interactivo): sin marco ni texto estático.
    if (! minimal)
    {
        g.setColour (juce::Colours::black);
        g.fillRoundedRectangle (led.expanded (2.5f), 4.0f);
    }

    if (on)
    {
        g.setColour (juce::Colour (0xffffb020).withAlpha (0.25f));
        g.fillEllipse (led.expanded (5.0f));
    }

    g.setColour (on ? juce::Colour (0xffffc857) : juce::Colour (0xff5b4a2c));
    g.fillRoundedRectangle (led, 3.0f);

    if (! minimal)
    {
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.setFont (makeFont (10.5f));
        g.drawFittedText (button.getButtonText(),
                          area.withTrimmedTop (28.0f).toNearestInt(),
                          juce::Justification::centred, 2);
    }
}

//==============================================================================
FR1VocalRackEditor::FR1VocalRackEditor (FR1VocalRackProcessor& p)
    : juce::AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&laf);

    // Decodificación única del fondo: nunca en paint().
#if FR1_HAS_RACK_BG
    rackBg = juce::ImageCache::getFromMemory (RackAssets::rack_bg_png, RackAssets::rack_bg_pngSize);
    rackBgValid = rackBg.isValid();
#endif

    buildRack();

    int total = 0;
    for (const auto& r : rows)
        total += r->getPreferredHeight();

    // Altura: si hay imagen, proporcional al ancho fijo para no deformar el fondo.
    int height = total + 2 * kRackPadY;
    if (rackBgValid && rackBg.getWidth() > 0)
    {
        const double ratio = (double) rackBg.getHeight() / (double) rackBg.getWidth();
        height = juce::roundToInt ((double) kEditorWidth * ratio);
    }

    setResizable (false, false);
    setSize (kEditorWidth, height);
}

FR1VocalRackEditor::~FR1VocalRackEditor()
{
    setLookAndFeel (nullptr);
}

void FR1VocalRackEditor::buildRack()
{
    using P = fr1::P;
    using K = CellSpec::Kind;

    const bool transparent = rackBgValid;

    auto makeStyle = [transparent] (const char* title, const char* sub, juce::uint32 bg, juce::uint32 acc,
                                    juce::uint32 txt, int height, const char* onId, int leftW)
    {
        FR1RackRow::Style st;
        st.title       = title;
        st.subtitle    = sub;
        st.background  = juce::Colour (bg);
        st.accent      = juce::Colour (acc);
        st.text        = juce::Colour (txt);
        st.height      = height;
        st.onParamId   = onId;
        st.leftWidth   = leftW;
        st.transparent = transparent;
        return st;
    };

    auto add = [this] (FR1RackRow::Style st, std::vector<CellSpec> cells)
    {
        rows.push_back (std::make_unique<FR1RackRow> (processor, std::move (st), std::move (cells)));
        addAndMakeVisible (*rows.back());
    };

    const juce::Colour red     (0xffd0342c);
    const juce::Colour magenta (0xffe056fd);
    const juce::Colour teal    (0xff20b2aa);
    const juce::Colour blue    (0xff2f7de1);
    const juce::Colour silver  (0xffd9d9d9);

    // 1. Header (posiciones absolutas con imagen)
    {
        auto st = makeStyle ("FR1-VOCAL RACK", "", 0xffcfcdc5, 0xff333333, 0xff1e1e1e, 64, nullptr, 300);
        if (transparent) { st.placed = kHeaderControls; st.placedCount = countOf (kHeaderControls); }
        add (std::move (st),
             { toggleSpec (P::in, "IN", 0.7f),
               toggleSpec (P::bypass, "BYPASS", 0.8f),
               presetsSpec (0.9f),
               valueKnobSpec (P::trim, "TRIM", " dB", 1.0f, juce::Colour (0xff333333)) });
    }

    // 2. PRE-AMP NF-73 (posiciones absolutas con imagen)
    {
        auto st = makeStyle ("NF-73", "PRE-AMP", 0xff2e4a69, 0xff4a90e2, 0xfff0f0f0, 124,
                             fr1::pid (P::preOn), kLeftPanelWidth);
        if (transparent) { st.placed = kNf73Controls; st.placedCount = countOf (kNf73Controls); }
        add (std::move (st),
             { meterSpec (K::VU, "VU", &FR1VocalRackProcessor::getVuDb, 1.6f),
               toggleSpec (P::preMic, "MIC/LINE", 1.0f),
               knobSpec (P::preGain, "GAIN", 1.1f, red),
               knobSpec (P::preHF, "HF"),
               knobSpec (P::preMF, "MF"),
               knobSpec (P::preLF, "LF"),
               comboSpec (P::preHpf, "HPF", fr1::kHpfChoices, 1.0f),
               toggleSpec (P::prePhase, "PHASE", 0.8f),
               toggleSpec (P::preEql, "EQL", 0.8f) });
    }

    // 3. COMP 1 DISCOMP
    add (makeStyle ("DISCOMP", "COMPRESSOR", 0xff1b1b1b, 0xffe6a23c, 0xffeeeeee, 120,
                    fr1::pid (P::c1On), kLeftPanelWidth),
         { knobSpec (P::c1In, "INPUT"),
           knobSpec (P::c1Att, "ATTACK"),
           knobSpec (P::c1Rel, "RELEASE"),
           knobSpec (P::c1Out, "OUTPUT"),
           comboSpec (P::c1Ratio, "RATIO", fr1::kRatioChoices, 1.0f),
           meterSpec (K::GrLeds, "GAIN REDUCTION", &FR1VocalRackProcessor::getComp1GrDb, 1.8f) });

    // 4. GATE ZF7 (subtítulo en ASCII para evitar mojibake)
    add (makeStyle ("GATE", "ZF7 - NOISE GATE", 0xff3a5170, 0xff7fb3ff, 0xffffffff, 104,
                    fr1::pid (P::gateOn), kLeftPanelWidth),
         { meterSpec (K::GrBar, "GATE GR", &FR1VocalRackProcessor::getGateGrDb, 0.8f),
           knobSpec (P::gateThr, "THRESHOLD"),
           knobSpec (P::gateRange, "RANGE"),
           knobSpec (P::gateAtt, "ATTACK"),
           knobSpec (P::gateRel, "RELEASE") });

    // 5. EQ-10
    add (makeStyle ("EQ-10", "GRAPHIC EQUALIZER", 0xff1d1d1d, 0xff52c7a5, 0xffeeeeee, 120,
                    fr1::pid (P::eqOn), kLeftPanelWidth),
         { faderSpec (P::eqB0, "31"),  faderSpec (P::eqB1, "63"),  faderSpec (P::eqB2, "125"),
           faderSpec (P::eqB3, "250"), faderSpec (P::eqB4, "500"), faderSpec (P::eqB5, "1K"),
           faderSpec (P::eqB6, "2K"),  faderSpec (P::eqB7, "4K"),  faderSpec (P::eqB8, "8K"),
           faderSpec (P::eqB9, "16K"), toggleSpec (P::eqIn, "IN", 0.7f) });

    // 6. COMP 2 FA-76
    add (makeStyle ("FA-76", "COMPRESSOR", 0xff1b1b1b, 0xffe6a23c, 0xffeeeeee, 120,
                    fr1::pid (P::c2On), kLeftPanelWidth),
         { knobSpec (P::c2In, "INPUT"),
           knobSpec (P::c2Att, "ATTACK"),
           knobSpec (P::c2Rel, "RELEASE"),
           knobSpec (P::c2Out, "OUTPUT"),
           comboSpec (P::c2Ratio, "RATIO", fr1::kRatioChoices, 1.0f),
           meterSpec (K::GrLeds, "GAIN REDUCTION", &FR1VocalRackProcessor::getComp2GrDb, 1.8f) });

    // 7. DMHB
    add (makeStyle ("DMHB", "TONAL CORRECTOR", 0xff7b2d7f, 0xffe056fd, 0xffffffff, 88,
                    fr1::pid (P::dmOn), kLeftPanelWidth),
         { knobSpec (P::dmDeess,  "DE-ESS",     1.0f, magenta),
           knobSpec (P::dmMuddy,  "MUDDY",      1.0f, teal),
           knobSpec (P::dmHarsh,  "HARSHNESS",  1.0f, blue),
           knobSpec (P::dmBright, "BRIGHTNESS", 1.0f, silver) });

    // 8. TIME FX: 11 columnas de igual ancho
    add (makeStyle ("TIME FX", "REVERB & DELAY", 0xff1f1f1f, 0xff62b0ff, 0xffeeeeee, 128,
                    fr1::pid (P::fxOn), kLeftPanelWidth),
         { toggleSpec (P::fxBpm, "BPM SYNC"),
           knobSpec (P::fxDelTime,  "DLY TIME"),
           knobSpec (P::fxDelFb,    "FEEDBACK"),
           knobSpec (P::fxDelMix,   "DLY MIX"),
           knobSpec (P::fxDelDuck,  "DLY DUCK"),
           comboSpec (P::fxRevType, "REV TYPE", fr1::kRevChoices),
           knobSpec (P::fxRevDecay, "DECAY"),
           knobSpec (P::fxRevDamp,  "DAMP"),
           knobSpec (P::fxRevMix,   "REV MIX"),
           knobSpec (P::fxRevDuck,  "REV DUCK") });
}

//==============================================================================
namespace
{
/** Dibuja contornos y etiquetas (nombre, px y normalizadas) de cada componente visible.
    Solo se usa en modo debug con rack_bg.png. No captura clics ni cambia estado. */
void drawLayoutDebug (juce::Graphics& g, const juce::Component& parent, juce::Point<int> origin,
                      juce::Rectangle<int> editorArea, int depth, int& index)
{
    static constexpr juce::uint32 palette[] = { 0xffff5555, 0xff55ff55, 0xff55aaff, 0xffffff55,
                                                0xff55ffff, 0xffff55ff, 0xffffaa33, 0xffffffff };
    constexpr int kPaletteSize = static_cast<int> (sizeof (palette) / sizeof (palette[0]));

    const auto font = makeFont (9.0f);
    const float lineH = font.getHeight();
    const float W = (float) juce::jmax (1, editorArea.getWidth());
    const float H = (float) juce::jmax (1, editorArea.getHeight());

    for (int i = 0; i < parent.getNumChildComponents(); ++i)
    {
        const juce::Component* child = parent.getChildComponent (i);
        if (child == nullptr || ! child->isVisible())
            continue;

        const juce::Rectangle<int> r = child->getBounds().translated (origin.x, origin.y);
        const juce::Colour col (palette[index % kPaletteSize]);
        ++index;

        g.setColour (col);
        g.drawRect (juce::Rectangle<float> (r.toFloat()), 1.0f);

        if (depth <= 1)
        {
            const juce::String name = child->getComponentID().isNotEmpty() ? child->getComponentID()
                                                                           : juce::String ("ctrl");
            const juce::String line1 = name;
            const juce::String line2 = juce::String::formatted ("px %d,%d %dx%d",
                                                                r.getX(), r.getY(), r.getWidth(), r.getHeight());
            const juce::String line3 = juce::String::formatted ("n %.3f,%.3f %.3f,%.3f",
                                                                r.getX() / W, r.getY() / H,
                                                                r.getWidth() / W, r.getHeight() / H);

            const float boxW = juce::jmax (font.getStringWidthFloat (line1),
                                           font.getStringWidthFloat (line2),
                                           font.getStringWidthFloat (line3)) + 8.0f;
            const juce::Rectangle<float> box ((float) r.getX() + 2.0f, (float) r.getY() + 2.0f,
                                              boxW, lineH * 3.0f + 4.0f);

            g.setColour (juce::Colours::black.withAlpha (0.65f));
            g.fillRect (box);

            g.setColour (col);
            g.setFont (font);
            g.drawText (line1, box.withTrimmedTop (2.0f).removeFromTop (lineH), juce::Justification::left, false);
            g.drawText (line2, box.withTrimmedTop (2.0f + lineH).removeFromTop (lineH), juce::Justification::left, false);
            g.drawText (line3, box.withTrimmedTop (2.0f + 2.0f * lineH).removeFromTop (lineH), juce::Justification::left, false);
        }

        if (depth < 2)
            drawLayoutDebug (g, *child, r.getPosition(), editorArea, depth + 1, index);
    }
}
} // namespace

void FR1VocalRackEditor::paint (juce::Graphics& g)
{
    if (rackBgValid)
    {
        // Fondo escalado a la altura proporcional calculada en el constructor.
        g.drawImage (rackBg, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
        return;
    }

    // Fallback procedural (sin assets/rack_bg.png)
    g.fillAll (juce::Colour (0xff0c0c0c));

    const auto bounds = getLocalBounds().toFloat();
    constexpr float woodW = 22.0f, metalW = 8.0f;

    for (int side = 0; side < 2; ++side)
    {
        const bool left = (side == 0);
        const float woodX  = left ? 0.0f : bounds.getWidth() - woodW;
        const float metalX = left ? woodW : bounds.getWidth() - woodW - metalW;

        // Madera
        const juce::Rectangle<float> wood (woodX, 0.0f, woodW, bounds.getHeight());
        juce::ColourGradient grad (juce::Colour (0xffc17a3c), wood.getX(), 0.0f,
                                   juce::Colour (0xff5e3115), wood.getRight(), 0.0f, false);
        g.setGradientFill (grad);
        g.fillRect (wood);

        // Chasis metálico
        g.setColour (juce::Colour (0xff2b2b2b));
        g.fillRect (metalX, 0.0f, metalW, bounds.getHeight());

        // Tornillos
        g.setColour (juce::Colour (0xff9a9a9a));
        const float screwX = metalX + metalW * 0.5f;
        for (int k = 0; k < 6; ++k)
        {
            const float y = 24.0f + (float) k * (bounds.getHeight() - 48.0f) / 5.0f;
            g.fillEllipse (screwX - 3.0f, y - 3.0f, 6.0f, 6.0f);
        }
    }
}

void FR1VocalRackEditor::paintOverChildren (juce::Graphics& g)
{
    // Overlay de depuración: se pinta después de los hijos, así no queda tapado por knobs ni combos.
    if (rackBgValid && kShowLayoutDebug)
    {
        int index = 0;
        drawLayoutDebug (g, *this, juce::Point<int> (0, 0), getLocalBounds(), 0, index);
    }
}

void FR1VocalRackEditor::resized()
{
    if (rackBgValid && rows.size() == (size_t) kNumRackBands)
    {
        // Cada franja ocupa su banda de rack_bg.png: la cabecera queda arriba y cada módulo
        // en su propia franja, sin desplazamiento acumulado.
        const auto  b = getLocalBounds();
        const float H = (float) b.getHeight();

        for (int i = 0; i < kNumRackBands; ++i)
        {
            const int top    = juce::roundToInt (kRackBands[i].y0 * H);
            const int bottom = juce::roundToInt (kRackBands[i].y1 * H);
            rows[(size_t) i]->setBounds (kRackPadX, top,
                                         b.getWidth() - 2 * kRackPadX, bottom - top);
        }
        return;
    }

    // Sin imagen: apilado con alturas preferidas.
    auto area = getLocalBounds().reduced (kRackPadX, kRackPadY);
    for (auto& r : rows)
        r->setBounds (area.removeFromTop (r->getPreferredHeight()));
}
