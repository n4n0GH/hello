/*
 * SPDX-FileCopyrightText: 2014 Hugo Pereira Da Costa <hugo.pereira@free.fr>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "hellohelper.h"

#include <cmath>

#include "hello.h"
#include "hellopropertynames.h"

#include <KColorScheme>
#include <KColorUtils>
#include <KIconLoader>
#include <KWindowSystem>
#include <qobject.h>
#if __has_include(<KX11Extras>)
#include <KX11Extras>
#endif

#include <QApplication>
#include <QDockWidget>
#include <QFileInfo>
#include <QMainWindow>
#include <QMdiArea>
#include <QMenuBar>
#include <QPainter>
#include <QStyleOption>
#include <QTreeView>
#include <QWindow>

#include <QDialog>
#include <algorithm>

namespace Hello
{
//* contrast for arrow and treeline rendering
static const qreal arrowShade = 0.15;

static const qreal highlightBackgroundAlpha = Metrics::Blend_Value;

static const auto radioCheckSunkenDarkeningFactor = 110;

PaletteChangedEventFilter::PaletteChangedEventFilter(Helper *helper)
    : QObject(helper)
    , _helper(helper)
{
}

bool PaletteChangedEventFilter::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::ApplicationPaletteChange || watched != qApp) {
        return QObject::eventFilter(watched, event);
    }
    if (!qApp->property("KDE_COLOR_SCHEME_PATH").isValid()) {
        return QObject::eventFilter(watched, event);
    }
    const auto path = qApp->property("KDE_COLOR_SCHEME_PATH").toString();
    if (!path.isEmpty()) {
        KConfig config(path, KConfig::SimpleConfig);
        KConfigGroup group(config.group(QStringLiteral("WM")));
        const QPalette palette(QApplication::palette());
        _helper->_activeTitleBarColor = group.readEntry("activeBackground", palette.color(QPalette::Active, QPalette::Highlight));
        _helper->_activeTitleBarTextColor = group.readEntry("activeForeground", palette.color(QPalette::Active, QPalette::HighlightedText));
        _helper->_inactiveTitleBarColor = group.readEntry("inactiveBackground", palette.color(QPalette::Disabled, QPalette::Highlight));
        _helper->_inactiveTitleBarTextColor = group.readEntry("inactiveForeground", palette.color(QPalette::Disabled, QPalette::HighlightedText));
    }
    return QObject::eventFilter(watched, event);
}

//____________________________________________________________________
Helper::Helper(KSharedConfig::Ptr config)
    : QObject()
    , _config(std::move(config))
    , _kwinConfig(KSharedConfig::openConfig("kwinrc"))
    , _eventFilter(new PaletteChangedEventFilter(this))
{
}

//____________________________________________________________________
KSharedConfig::Ptr Helper::config() const
{
    return _config;
}

//____________________________________________________________________
void Helper::loadConfig()
{
    _viewFocusBrush = KStatefulBrush(KColorScheme::View, KColorScheme::FocusColor);
    _viewHoverBrush = KStatefulBrush(KColorScheme::View, KColorScheme::HoverColor);
    _viewNegativeTextBrush = KStatefulBrush(KColorScheme::View, KColorScheme::NegativeText);
    _viewNeutralTextBrush = KStatefulBrush(KColorScheme::View, KColorScheme::NeutralText);

    const QPalette palette(QApplication::palette());
    _config->reparseConfiguration();
    _kwinConfig->reparseConfiguration();
    _cachedAutoValid = false;

    KConfigGroup globalGroup(_config->group(QStringLiteral("WM")));
    _activeTitleBarColor = globalGroup.readEntry("activeBackground", palette.color(QPalette::Active, QPalette::Highlight));
    _activeTitleBarTextColor = globalGroup.readEntry("activeForeground", palette.color(QPalette::Active, QPalette::HighlightedText));
    _inactiveTitleBarColor = globalGroup.readEntry("inactiveBackground", palette.color(QPalette::Disabled, QPalette::Highlight));
    _inactiveTitleBarTextColor = globalGroup.readEntry("inactiveForeground", palette.color(QPalette::Disabled, QPalette::HighlightedText));
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    _contrastBias = KColorScheme::frameContrast();
#else
    _contrastBias = 0.2;
#endif

    if (const QString colorSchemePath = qApp->property("KDE_COLOR_SCHEME_PATH").toString(); !colorSchemePath.isEmpty()) {
        KConfig config(colorSchemePath, KConfig::SimpleConfig);
        KConfigGroup appGroup(config.group(QStringLiteral("WM")));
        _activeTitleBarColor = appGroup.readEntry("activeBackground", _activeTitleBarColor);
        _activeTitleBarTextColor = appGroup.readEntry("activeForeground", _activeTitleBarTextColor);
        _inactiveTitleBarColor = appGroup.readEntry("inactiveBackground", _inactiveTitleBarColor);
        _inactiveTitleBarTextColor = appGroup.readEntry("inactiveForeground", _inactiveTitleBarTextColor);
    }
}

void Helper::installEventFilter(QApplication *app) const
{
    if (app) {
        app->installEventFilter(_eventFilter);
    }
}

void Helper::removeEventFilter(QApplication *app) const
{
    if (app) {
        app->removeEventFilter(_eventFilter);
    }
}

QColor transparentize(const QColor &color, qreal amount)
{
    auto clone = color;
    clone.setAlphaF(amount);
    return clone;
}

//____________________________________________________________________
QColor Helper::frameOutlineColor(const QPalette &palette, bool mouseOver, bool hasFocus, qreal opacity, AnimationMode mode) const
{
    QColor outline(KColorUtils::mix(palette.color(QPalette::Window), palette.color(QPalette::WindowText), frameIntensityBias()));

    // focus takes precedence over hover
    if (mode == AnimationFocus) {
        const QColor focus(focusColor(palette));
        const QColor hover(hoverColor(palette));

        if (mouseOver) {
            outline = KColorUtils::mix(hover, focus, opacity);
        } else {
            outline = KColorUtils::mix(outline, focus, opacity);
        }

    } else if (hasFocus) {
        outline = focusColor(palette);

    } else if (mode == AnimationHover) {
        const QColor hover(hoverColor(palette));
        outline = KColorUtils::mix(outline, hover, opacity);

    } else if (mouseOver) {
        outline = hoverColor(palette);
    }

    return outline;
}

//____________________________________________________________________
QColor Helper::focusOutlineColor(const QPalette &palette) const
{
    return KColorUtils::mix(focusColor(palette), palette.color(QPalette::WindowText), 0.15);
}

//____________________________________________________________________
QColor Helper::hoverOutlineColor(const QPalette &palette) const
{
    return KColorUtils::mix(hoverColor(palette), palette.color(QPalette::WindowText), 0.15);
}

//____________________________________________________________________
QColor Helper::sidePanelOutlineColor(const QPalette &palette, bool hasFocus, qreal opacity, AnimationMode mode) const
{
    QColor outline(palette.color(QPalette::Inactive, QPalette::Highlight));
    const QColor &focus = palette.color(QPalette::Active, QPalette::Highlight);

    if (mode == AnimationFocus) {
        outline = KColorUtils::mix(outline, focus, opacity);

    } else if (hasFocus) {
        outline = focus;
    }

    return outline;
}

//____________________________________________________________________
QColor Helper::frameBackgroundColor(const QPalette &palette, QPalette::ColorGroup group) const
{
    return KColorUtils::mix(palette.color(group, QPalette::Window), palette.color(group, QPalette::Base), Metrics::Blend_Value);
}

//____________________________________________________________________
QColor Helper::arrowColor(const QPalette &palette, QPalette::ColorGroup group, QPalette::ColorRole role) const
{
    switch (role) {
    case QPalette::Text:
        return KColorUtils::mix(palette.color(group, QPalette::Text), palette.color(group, QPalette::Base), arrowShade);
    case QPalette::WindowText:
        return KColorUtils::mix(palette.color(group, QPalette::WindowText), palette.color(group, QPalette::Window), arrowShade);
    case QPalette::ButtonText:
        return KColorUtils::mix(palette.color(group, QPalette::ButtonText), palette.color(group, QPalette::Button), arrowShade);
    default:
        return palette.color(group, role);
    }
}

//____________________________________________________________________
QColor Helper::arrowColor(const QPalette &palette, bool mouseOver, bool hasFocus, qreal opacity, AnimationMode mode) const
{
    QColor outline(arrowColor(palette, QPalette::WindowText));
    if (mode == AnimationHover) {
        const QColor focus(focusColor(palette));
        const QColor hover(hoverColor(palette));
        if (hasFocus) {
            outline = KColorUtils::mix(focus, hover, opacity);
        } else {
            outline = KColorUtils::mix(outline, hover, opacity);
        }

    } else if (mouseOver) {
        outline = hoverColor(palette);

    } else if (mode == AnimationFocus) {
        const QColor focus(focusColor(palette));
        outline = KColorUtils::mix(outline, focus, opacity);

    } else if (hasFocus) {
        outline = focusColor(palette);
    }

    return outline;
}

//____________________________________________________________________
QColor Helper::sliderOutlineColor(const QPalette &palette, bool mouseOver, bool hasFocus, qreal opacity, AnimationMode mode) const
{
    // El Capitan shows no hover effect; keyboard focus shows as Breeze's frame in the highlight color
    Q_UNUSED(mouseOver)
    const QColor outline(KColorUtils::mix(palette.color(QPalette::Button), palette.color(QPalette::ButtonText), 0.3));
    if (mode == AnimationFocus) {
        return KColorUtils::mix(outline, focusColor(palette), opacity);
    }
    return hasFocus ? focusColor(palette) : outline;
}

//____________________________________________________________________
QColor Helper::scrollBarHandleColor(const QPalette &palette, bool mouseOver, bool hasFocus, qreal opacity, AnimationMode mode) const
{
    // El Capitan: a gray scroller, darker under the mouse; focus does not change it
    Q_UNUSED(hasFocus)
    const QColor normal(alphaColor(palette.color(QPalette::WindowText), 0.38));
    const QColor hover(alphaColor(palette.color(QPalette::WindowText), 0.55));

    if (mode == AnimationHover) {
        return KColorUtils::mix(normal, hover, opacity);
    }
    return mouseOver ? hover : normal;
}

//______________________________________________________________________________
QColor Helper::checkBoxIndicatorColor(const QPalette &palette, bool mouseOver, bool active, qreal opacity, AnimationMode mode) const
{
    QColor color(KColorUtils::mix(palette.color(QPalette::Window), palette.color(QPalette::WindowText), 0.6));
    if (mode == AnimationHover) {
        const QColor focus(focusColor(palette));
        const QColor hover(hoverColor(palette));
        if (active) {
            color = KColorUtils::mix(focus, hover, opacity);
        } else {
            color = KColorUtils::mix(color, hover, opacity);
        }

    } else if (mouseOver) {
        color = hoverColor(palette);

    } else if (active) {
        color = focusColor(palette);
    }

    return color;
}

//______________________________________________________________________________
QColor Helper::separatorColor(const QPalette &palette) const
{
    return KColorUtils::mix(palette.color(QPalette::Window), palette.color(QPalette::WindowText), frameIntensityBias());
}

//______________________________________________________________________________
QPalette Helper::disabledPalette(const QPalette &source, qreal ratio) const
{
    QPalette copy(source);

    const QList<QPalette::ColorRole> roles =
        {QPalette::Window, QPalette::Highlight, QPalette::WindowText, QPalette::ButtonText, QPalette::Text, QPalette::Button};
    for (const QPalette::ColorRole &role : roles) {
        copy.setColor(role, KColorUtils::mix(source.color(QPalette::Active, role), source.color(QPalette::Disabled, role), 1.0 - ratio));
    }

    return copy;
}

//____________________________________________________________________
QColor Helper::alphaColor(QColor color, qreal alpha) const
{
    if (alpha >= 0 && alpha < 1.0) {
        color.setAlphaF(alpha * color.alphaF());
    }
    return color;
}

//______________________________________________________________________________
void Helper::renderDebugFrame(QPainter *painter, const QRectF &rect) const
{
    painter->save();
    painter->setRenderHints(QPainter::Antialiasing);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(Qt::red);
    painter->drawRect(strokedRect(rect));
    painter->restore();
}

//______________________________________________________________________________
void Helper::renderFocusRect(QPainter *painter, const QRectF &rect, const QBrush &brush, const QColor &outline, Sides sides) const
{
    painter->save();
    painter->setRenderHints(QPainter::Antialiasing);
    painter->setBrush(brush);

    if (!(outline.isValid() && sides)) {
        painter->setPen(Qt::NoPen);
        painter->drawRect(rect);

    } else {
        painter->setClipRect(rect);

        QRectF copy(strokedRect(rect));

        const qreal radius(frameRadius(PenWidth::Frame));
        if (!(sides & SideTop)) {
            copy.adjust(0, -radius, 0, 0);
        }
        if (!(sides & SideBottom)) {
            copy.adjust(0, 0, 0, radius);
        }
        if (!(sides & SideLeft)) {
            copy.adjust(-radius, 0, 0, 0);
        }
        if (!(sides & SideRight)) {
            copy.adjust(0, 0, radius, 0);
        }

        painter->setPen(outline);
        // painter->setBrush( Qt::NoBrush );
        painter->drawRoundedRect(copy, radius, radius);
    }

    painter->restore();
}

//______________________________________________________________________________
void Helper::renderItemBox(QPainter *painter, const QRectF &rect, const QBrush &brush, const QColor &outline) const
{
    /*
    a stroked outline would sit across screen pixels at fractional scales: along the straight sides it blurs over
    two of them and looks thicker than in the corners. Snapped to screen pixels, with the outline a ring exactly one
    screen pixel wide, the sides are crisp and as thin as the corners.
    */
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);

    const QRectF outer = snappedToDevicePixels(painter, rect);
    const qreal radius = frameRadius();
    QPainterPath outerPath;
    outerPath.addRoundedRect(outer, radius, radius);

    if (!outline.isValid()) {
        painter->fillPath(outerPath, brush);
        painter->restore();
        return;
    }

    const QTransform transform = painter->deviceTransform();
    const qreal pixelWidth = transform.m11() > 0 ? 1 / transform.m11() : 1;
    const qreal pixelHeight = transform.m22() > 0 ? 1 / transform.m22() : 1;
    const QRectF inner = outer.adjusted(pixelWidth, pixelHeight, -pixelWidth, -pixelHeight);
    const qreal innerRadius = qMax<qreal>(radius - pixelWidth, 0);
    QPainterPath innerPath;
    innerPath.addRoundedRect(inner, innerRadius, innerRadius);

    painter->fillPath(innerPath, brush);

    QPainterPath ring(outerPath);
    ring.addPath(innerPath);
    ring.setFillRule(Qt::OddEvenFill);
    painter->fillPath(ring, outline);

    painter->restore();
}

//______________________________________________________________________________
void Helper::renderFocusLine(QPainter *painter, const QRectF &rect, const QColor &color) const
{
    if (!color.isValid()) {
        return;
    }

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(color);

    painter->translate(0, 2);
    painter->drawLine(rect.bottomLeft(), rect.bottomRight());
    painter->restore();
}

//______________________________________________________________________________
void Helper::renderFrameWithSides(QPainter *painter, const QRectF &rect, const QColor &color, Qt::Edges edges, const QColor &outline) const
{
    painter->save();

    painter->setRenderHint(QPainter::Antialiasing);

    QRectF frameRect(rect);

    // set brush
    painter->setBrush(color);
    painter->setPen(Qt::NoPen);

    // render
    painter->drawRect(frameRect);

    // set brush again
    painter->setBrush(Qt::NoBrush);
    painter->setPen(outline);

    // manually apply the effects of StrokedRect here but only to the edges with a frame
    if (edges & Qt::LeftEdge) {
        frameRect.adjust(0.5, 0.0, 0.0, 0.0);
    }
    if (edges & Qt::RightEdge) {
        frameRect.adjust(0.0, 0, -0.5, 0.0);
    }
    if (edges & Qt::TopEdge) {
        frameRect.adjust(0.0, 0.5, 0.0, 0.0);
    }
    if (edges & Qt::BottomEdge) {
        frameRect.adjust(0.0, 0.0, 0.0, -0.5);
    }

    // draw lines
    if (edges & Qt::LeftEdge) {
        painter->drawLine(QLineF(frameRect.topLeft(), frameRect.bottomLeft()));
    }
    if (edges & Qt::RightEdge) {
        painter->drawLine(QLineF(frameRect.topRight(), frameRect.bottomRight()));
    }
    if (edges & Qt::TopEdge) {
        painter->drawLine(QLineF(frameRect.topLeft(), frameRect.topRight()));
    }
    if (edges & Qt::BottomEdge) {
        painter->drawLine(QLineF(frameRect.bottomLeft(), frameRect.bottomRight()));
    }

    painter->restore();
}

//______________________________________________________________________________
void Helper::renderFrame(QPainter *painter, const QRectF &rect, const QColor &color, const QColor &outline) const
{
    painter->setRenderHint(QPainter::Antialiasing);

    QRectF frameRect(rect);
    qreal radius(frameRadius(PenWidth::NoPen));

    // set pen
    if (outline.isValid()) {
        painter->setPen(outline);
        frameRect = strokedRect(frameRect);
        radius = frameRadiusForNewPenWidth(radius, PenWidth::Frame);

    } else {
        painter->setPen(Qt::NoPen);
    }

    // set brush
    if (color.isValid()) {
        painter->setBrush(color);
    } else {
        painter->setBrush(Qt::NoBrush);
    }

    // render
    painter->drawRoundedRect(frameRect, radius, radius);
}

//______________________________________________________________________________
void Helper::renderSidePanelFrame(QPainter *painter, const QRectF &rect, const QColor &outline, Side side) const
{
    // check color
    if (!outline.isValid()) {
        return;
    }

    // adjust rect
    QRectF frameRect(strokedRect(rect));

    // setup painter
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(outline);

    // render
    switch (side) {
    default:
    case SideLeft:
        painter->drawLine(frameRect.topRight(), frameRect.bottomRight());
        break;

    case SideTop:
        painter->drawLine(frameRect.topLeft(), frameRect.topRight());
        break;

    case SideRight:
        painter->drawLine(frameRect.topLeft(), frameRect.bottomLeft());
        break;

    case SideBottom:
        painter->drawLine(frameRect.bottomLeft(), frameRect.bottomRight());
        break;

    case AllSides: {
        const qreal radius(frameRadius(PenWidth::Frame));
        painter->drawRoundedRect(frameRect, radius, radius);
        break;
    }
    }
}

//______________________________________________________________________________
void Helper::renderMenuFrame(QPainter *painter, const QRectF &rect, const QColor &color, const QColor &outline, bool roundCorners, Qt::Edges seamlessEdges)
    const
{
    painter->save();

    // set brush
    if (color.isValid()) {
        painter->setBrush(color);
    } else {
        painter->setBrush(Qt::NoBrush);
    }

    // We simulate being able to independently adjust corner radii by
    // setting a clip region and then extending the rectangle beyond it.
    if (seamlessEdges != Qt::Edges()) {
        painter->setClipRect(rect);
    }

    if (roundCorners) {
        painter->setRenderHint(QPainter::Antialiasing);
        QRectF frameRect(rect);

        qreal radius(Metrics::Frame_FrameRadius);

        frameRect.adjust( //
            seamlessEdges.testFlag(Qt::LeftEdge) ? -radius : 0,
            seamlessEdges.testFlag(Qt::TopEdge) ? -radius : 0,
            seamlessEdges.testFlag(Qt::RightEdge) ? radius : 0,
            seamlessEdges.testFlag(Qt::BottomEdge) ? radius : 0);

        // set pen
        if (outline.isValid()) {
            painter->setPen(outline);
            frameRect = strokedRect(frameRect);
            radius = frameRadiusForNewPenWidth(radius, PenWidth::Frame);

        } else {
            painter->setPen(Qt::NoPen);
        }

        // render
        painter->drawRoundedRect(frameRect, radius, radius);

    } else {
        painter->setRenderHint(QPainter::Antialiasing, false);
        QRectF frameRect(rect);

        frameRect.adjust( //
            seamlessEdges.testFlag(Qt::LeftEdge) ? 1 : 0,
            seamlessEdges.testFlag(Qt::TopEdge) ? 1 : 0,
            seamlessEdges.testFlag(Qt::RightEdge) ? -1 : 0,
            seamlessEdges.testFlag(Qt::BottomEdge) ? -1 : 0);

        if (outline.isValid()) {
            painter->setPen(outline);
            frameRect.adjust(0, 0, -1, -1);

        } else {
            painter->setPen(Qt::NoPen);
        }

        painter->drawRect(frameRect);
    }

    painter->restore();
}

QRegion Helper::menuFrameRegion(const QMenu *widget)
{
    if (!widget) {
        return {};
    }

    const bool hasAlpha(hasAlphaChannel(widget));
    const auto seamlessEdges = menuSeamlessEdges(widget);
    const auto roundCorners = hasAlpha;

    if (roundCorners) {
        QRectF frameRect(widget->rect());

        qreal radius(Metrics::Frame_FrameRadius);

        frameRect.adjust( //
            seamlessEdges.testFlag(Qt::LeftEdge) ? -radius : 0,
            seamlessEdges.testFlag(Qt::TopEdge) ? -radius : 0,
            seamlessEdges.testFlag(Qt::RightEdge) ? radius : 0,
            seamlessEdges.testFlag(Qt::BottomEdge) ? radius : 0);

        // outline is always valid/drawn
        frameRect = strokedRect(frameRect);
        radius = frameRadiusForNewPenWidth(radius, PenWidth::Frame);

        QPainterPath path;
        path.addRoundedRect(frameRect, radius, radius);
        return QRegion(path.toFillPolygon().toPolygon()).intersected(widget->rect());
    }

    return QRegion(widget->rect());
}

//______________________________________________________________________________
void Helper::renderButtonFrame(QPainter *painter,
                               const QRectF &rect,
                               const QPalette &palette,
                               const QHash<QByteArray, bool> &stateProperties,
                               qreal bgAnimation,
                               qreal penAnimation) const
{
    bool enabled = stateProperties.value("enabled", true);
    bool visualFocus = stateProperties.value("visualFocus");
    bool hovered = stateProperties.value("hovered");
    bool down = stateProperties.value("down");
    bool checked = stateProperties.value("checked");
    bool flat = stateProperties.value("flat");
    bool defaultButton = stateProperties.value("defaultButton");
    bool hasNeutralHighlight = stateProperties.value("hasNeutralHighlight");
    bool isActiveWindow = stateProperties.value("isActiveWindow");
    const bool roundButton = stateProperties.value("roundButton");
    // flat buttons whose contents turn to the highlighted text color while pressed ask for the accent color then
    const bool pressedAccent = stateProperties.value("pressedAccent") && !hasNeutralHighlight;

    // don't render background if flat and not hovered, down, checked, or given visual focus
    if (flat && !(hovered || down || checked || visualFocus) && bgAnimation == AnimationData::OpacityInvalid && penAnimation == AnimationData::OpacityInvalid) {
        return;
    }

    /*
    solid buttons look like El Capitan's: no hover effect, the accent color for the default button of the
    active window and while pressed, fading in with the press animation. Flat buttons stay Breeze's.
    */
    if (!flat) {
        qreal accent = 0;
        if (enabled) {
            if ((defaultButton && isActiveWindow && !checked) || down) {
                accent = 1;
            } else if (bgAnimation != AnimationData::OpacityInvalid) {
                accent = bgAnimation;
            }
        }
        renderMacButtonFrame(painter, rect, palette, enabled, visualFocus, checked && !down, accent, hasNeutralHighlight, roundButton);
        return;
    }

    QRectF shadowedRect = this->shadowedRect(rect);
    QRectF frameRect = strokedRect(shadowedRect);
    // setting color group to work around KColorScheme feature
    const QColor &highlightColor = palette.color(!enabled ? QPalette::Disabled : QPalette::Active, QPalette::Highlight);
    QBrush bgBrush;
    QBrush penBrush;

    // Colors
    if (flat) {
        if (down && enabled && pressedAccent) {
            // pressed like solid buttons: the accent color, with the contents in the highlighted text color
            // (see Style::drawToolButtonComplexControl() and Style::drawPushButtonLabelControl())
            bgBrush = highlightColor;
        } else if (down && enabled) {
            bgBrush = alphaColor(highlightColor, highlightBackgroundAlpha);
        } else if (checked) {
            bgBrush = hasNeutralHighlight ? alphaColor(neutralText(palette), highlightBackgroundAlpha) : alphaColor(palette.buttonText().color(), 0.125);
            penBrush =
                hasNeutralHighlight ? neutralText(palette) : KColorUtils::mix(palette.button().color(), palette.buttonText().color(), frameIntensityBias());
        } else if (isActiveWindow && defaultButton) {
            bgBrush = alphaColor(highlightColor, 0.125);
            penBrush = KColorUtils::mix(highlightColor, KColorUtils::mix(palette.button().color(), palette.buttonText().color(), frameIntensityBias()), 0.5);
        } else {
            bgBrush = alphaColor(highlightColor, 0);
            penBrush = hasNeutralHighlight ? neutralText(palette) : bgBrush;
        }
    } else {
        if (down && enabled) {
            bgBrush = KColorUtils::mix(palette.button().color(), highlightColor, Metrics::Blend_Value);
        } else if (checked) {
            bgBrush = hasNeutralHighlight ? KColorUtils::mix(palette.button().color(), neutralText(palette), Metrics::Blend_Value)
                                          : KColorUtils::mix(palette.button().color(), palette.buttonText().color(), 0.125);
            penBrush =
                hasNeutralHighlight ? neutralText(palette) : KColorUtils::mix(palette.button().color(), palette.buttonText().color(), frameIntensityBias());
        } else if (isActiveWindow && defaultButton) {
            bgBrush = KColorUtils::mix(palette.button().color(), highlightColor, 0.2);
            penBrush = KColorUtils::mix(highlightColor, KColorUtils::mix(palette.button().color(), palette.buttonText().color(), frameIntensityBias()), 0.5);
        } else {
            bgBrush = palette.button().color();
            penBrush =
                hasNeutralHighlight ? neutralText(palette) : KColorUtils::mix(palette.button().color(), palette.buttonText().color(), frameIntensityBias());
        }
    }

    if ((hovered || visualFocus || down) && enabled) {
        penBrush = highlightColor;
    }

    // Animations
    if (bgAnimation != AnimationData::OpacityInvalid && enabled) {
        QColor color1 = bgBrush.color();
        // fading in towards the pressed color
        QColor color2 = flat ? (pressedAccent ? highlightColor : alphaColor(highlightColor, highlightBackgroundAlpha))
                             : KColorUtils::mix(palette.button().color(), highlightColor, Metrics::Blend_Value);
        bgBrush = KColorUtils::mix(color1, color2, bgAnimation);
    }
    if (penAnimation != AnimationData::OpacityInvalid && enabled) {
        QColor color1 = penBrush.color();
        QColor color2 = highlightColor;
        penBrush = KColorUtils::mix(color1, color2, penAnimation);
    }

    const qreal roundRadius = std::max(rect.width(), rect.height()) / 2;
    // Shadow
    if (isActiveWindow && !(flat || down || checked) && enabled) {
        const qreal shadowRadius = roundButton ? roundRadius : Metrics::Frame_FrameRadius - PenWidth::Shadow / 2;
        renderRoundedRectShadow(painter, shadowedRect, shadowColor(palette), shadowRadius);
    }

    // Render button
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setBrush(bgBrush);
    painter->setPen(QPen(penBrush, PenWidth::Frame));
    const qreal radius = roundButton ? roundRadius : frameRadius(PenWidth::Frame);
    painter->drawRoundedRect(frameRect, radius, radius);
}

//______________________________________________________________________________
QLinearGradient Helper::macControlGradient(const QRectF &rect, const QPalette &palette, qreal accent, bool sunken, bool neutralHighlight) const
{
    const QColor button(palette.color(QPalette::Button));
    const QColor text(palette.color(QPalette::ButtonText));
    const QColor accentColor(neutralHighlight ? neutralText(palette) : palette.color(QPalette::Highlight));

    // plain: almost flat, a touch darker towards the bottom; pressed in when sunken
    const QColor plainTop(sunken ? KColorUtils::mix(button, text, 0.16) : button);
    const QColor plainBottom(KColorUtils::mix(button, text, sunken ? 0.12 : 0.04));

    // the accent: lighter at the top, like El Capitan's blue buttons
    const QColor accentTop(KColorUtils::mix(accentColor, Qt::white, sunken ? 0.05 : 0.2));
    const QColor accentBottom(sunken ? accentColor.darker(112) : accentColor);

    QLinearGradient gradient(rect.topLeft(), rect.bottomLeft());
    gradient.setColorAt(0, KColorUtils::mix(plainTop, accentTop, accent));
    gradient.setColorAt(1, KColorUtils::mix(plainBottom, accentBottom, accent));
    return gradient;
}

//______________________________________________________________________________
QColor Helper::macControlOutline(const QPalette &palette, qreal accent, bool enabled, bool neutralHighlight) const
{
    const QColor plain(KColorUtils::mix(palette.color(QPalette::Button), palette.color(QPalette::ButtonText), enabled ? 0.26 : 0.14));
    const QColor accentColor((neutralHighlight ? neutralText(palette) : palette.color(QPalette::Highlight)).darker(118));
    return KColorUtils::mix(plain, accentColor, accent);
}

//______________________________________________________________________________
void Helper::renderMacButtonFrame(QPainter *painter,
                                  const QRectF &rect,
                                  const QPalette &palette,
                                  bool enabled,
                                  bool visualFocus,
                                  bool checked,
                                  qreal accent,
                                  bool neutralHighlight,
                                  bool roundButton) const
{
    const QRectF shadowedRect(this->shadowedRect(rect));
    const QRectF frameRect(strokedRect(shadowedRect));
    const qreal radius(roundButton ? std::max(rect.width(), rect.height()) / 2 : qreal(Metrics::Button_Radius));

    // a soft shadow under raised buttons
    if (enabled && !checked) {
        renderRoundedRectShadow(painter, shadowedRect, shadowColor(palette, 0.08 + 0.06 * accent), radius);
    }

    // the border; keyboard focus shows as Breeze's frame in the highlight color
    QColor outline(macControlOutline(palette, accent, enabled, neutralHighlight));
    if (visualFocus && enabled) {
        outline = accent > 0.5 ? palette.color(QPalette::Highlight).darker(140) : focusColor(palette);
    }

    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(QPen(outline, PenWidth::Frame));
    painter->setBrush(macControlGradient(frameRect, palette, accent, checked, neutralHighlight));
    painter->drawRoundedRect(frameRect, radius, radius);
}

//______________________________________________________________________________
void Helper::renderMacChevron(QPainter *painter, const QPointF &center, qreal width, const QColor &color, bool up) const
{
    const qreal height(width * 0.5);
    const qreal dy(up ? -height / 2 : height / 2);

    QPainterPath path;
    path.moveTo(center.x() - width / 2, center.y() - dy);
    path.lineTo(center.x(), center.y() + dy);
    path.lineTo(center.x() + width / 2, center.y() - dy);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.5);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(path);
    painter->restore();
}

//______________________________________________________________________________
void Helper::renderMacPopupCap(QPainter *painter, const QRectF &frameRect, qreal radius, const QPalette &palette, bool enabled, bool sunken, bool editable) const
{
    const qreal width(editable ? 19 : 17);
    const QRectF capRect(frameRect.right() - width, frameRect.top(), width, frameRect.height());
    const qreal accent(enabled ? 1 : 0);

    // the cap: the right end of the button's rounded rectangle, cut off straight on its left
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setClipRect(capRect.adjusted(0, -1, 1, 1), Qt::IntersectClip);
    painter->setPen(QPen(macControlOutline(palette, accent, enabled), PenWidth::Frame));
    painter->setBrush(macControlGradient(capRect, palette, accent, sunken));
    painter->drawRoundedRect(frameRect, radius, radius);
    painter->setPen(QPen(macControlOutline(palette, accent, enabled), PenWidth::Frame));
    painter->drawLine(capRect.topLeft(), capRect.bottomLeft());
    painter->restore();

    // the chevrons, in the text color of the accent color
    const QColor color(enabled ? palette.color(QPalette::HighlightedText) : arrowColor(palette, QPalette::Disabled, QPalette::ButtonText));
    const QPointF center(capRect.center());
    if (editable) {
        renderMacChevron(painter, center, 7, color, false);
    } else {
        renderMacChevron(painter, center - QPointF(0, 3), 6, color, true);
        renderMacChevron(painter, center + QPointF(0, 3), 6, color, false);
    }
}

//______________________________________________________________________________
void Helper::renderMacTextFieldFrame(QPainter *painter, const QRectF &rect, const QColor &background, const QColor &outline) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRectF frameRect(strokedRect(rect.adjusted(1, 1, -1, -1)));
    constexpr qreal radius = 2;

    painter->setPen(Qt::NoPen);
    painter->setBrush(background);
    painter->drawRoundedRect(frameRect, radius, radius);

    // the faint shadow inside the top edge
    QLinearGradient shadow(frameRect.topLeft(), frameRect.topLeft() + QPointF(0, 3));
    shadow.setColorAt(0, QColor::fromRgbF(0, 0, 0, 0.07));
    shadow.setColorAt(1, QColor::fromRgbF(0, 0, 0, 0));
    painter->setBrush(shadow);
    painter->drawRoundedRect(frameRect, radius, radius);

    if (outline.isValid()) {
        painter->setPen(QPen(outline, PenWidth::Frame));
        painter->setBrush(Qt::NoBrush);
        painter->drawRoundedRect(frameRect, radius, radius);
    }
    painter->restore();
}

//______________________________________________________________________________
void Helper::renderMacStepper(QPainter *painter, const QRectF &rect, const QPalette &palette, bool enabled) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRectF frameRect(strokedRect(rect));
    const qreal radius(std::min(qreal(Metrics::Button_Radius), frameRect.width() / 2));
    painter->setPen(QPen(macControlOutline(palette, 0, enabled), PenWidth::Frame));
    painter->setBrush(macControlGradient(frameRect, palette, 0, false));
    painter->drawRoundedRect(frameRect, radius, radius);

    // between the two halves
    painter->setPen(QPen(alphaColor(macControlOutline(palette, 0, enabled), 0.7), PenWidth::Frame));
    painter->drawLine(QPointF(frameRect.left() + 2, frameRect.center().y()), QPointF(frameRect.right() - 2, frameRect.center().y()));
    painter->restore();
}

//______________________________________________________________________________
void Helper::renderMacBox(QPainter *painter, const QRectF &rect, const QPalette &palette) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    const QColor text(palette.color(QPalette::WindowText));
    painter->setPen(QPen(alphaColor(text, 0.14), PenWidth::Frame));
    painter->setBrush(alphaColor(text, 0.035));
    const QRectF frameRect(strokedRect(rect));
    painter->drawRoundedRect(frameRect, Metrics::Frame_FrameRadius, Metrics::Frame_FrameRadius);
    painter->restore();
}

//______________________________________________________________________________
void Helper::renderMacSegment(QPainter *painter, const QRectF &rect, const QPalette &palette, Corners corners, bool selected, bool enabled, bool sunken) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRectF frameRect(strokedRect(rect));
    const qreal accent(selected && enabled ? 1 : 0);
    const QPainterPath path(roundedPath(frameRect, corners, Metrics::Button_Radius));

    // a soft shadow under the whole control: each segment adds its part
    painter->setPen(Qt::NoPen);
    painter->setBrush(shadowColor(palette, 0.08));
    painter->drawPath(path.translated(0, 1));

    painter->setPen(QPen(macControlOutline(palette, accent, enabled), PenWidth::Frame));
    painter->setBrush(macControlGradient(frameRect, palette, accent, sunken || (selected && !enabled)));
    painter->drawPath(path);
    painter->restore();
}

//______________________________________________________________________________
void Helper::renderMacMenuCheck(QPainter *painter, const QRectF &rect, const QColor &color, bool exclusive) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    const QRectF box(rect.adjusted(4, 4, -4, -4));
    if (exclusive) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(color);
        painter->drawEllipse(box.center(), 3, 3);
    } else {
        QPainterPath check;
        check.moveTo(box.left() + 0.15 * box.width(), box.top() + 0.52 * box.height());
        check.lineTo(box.left() + 0.4 * box.width(), box.top() + 0.78 * box.height());
        check.lineTo(box.left() + 0.88 * box.width(), box.top() + 0.18 * box.height());
        QPen pen(color, 1.8);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawPath(check);
    }
    painter->restore();
}

//______________________________________________________________________________
void Helper::renderToolBoxFrame(QPainter *painter, const QRectF &rect, int tabWidth, const QColor &outline) const
{
    if (!outline.isValid()) {
        return;
    }

    // round radius
    const qreal radius(frameRadius(PenWidth::Frame));
    const QSizeF cornerSize(2 * radius, 2 * radius);

    // if rect - tabwidth is even, need to increase tabWidth by 1 unit
    // for anti aliasing
    if (!((rect.toRect().width() - tabWidth) % 2)) {
        ++tabWidth;
    }

    // adjust rect for antialiasing
    QRectF baseRect(strokedRect(rect));

    // create path
    QPainterPath path;
    path.moveTo(0, baseRect.height() - 1);
    path.lineTo((baseRect.width() - tabWidth) / 2 - radius, baseRect.height() - 1);
    path.arcTo(QRectF(QPointF((baseRect.width() - tabWidth) / 2 - 2 * radius, baseRect.height() - 1 - 2 * radius), cornerSize), 270, 90);
    path.lineTo((baseRect.width() - tabWidth) / 2, radius);
    path.arcTo(QRectF(QPointF((baseRect.width() - tabWidth) / 2, 0), cornerSize), 180, -90);
    path.lineTo((baseRect.width() + tabWidth) / 2 - 1 - radius, 0);
    path.arcTo(QRectF(QPointF((baseRect.width() + tabWidth) / 2 - 1 - 2 * radius, 0), cornerSize), 90, -90);
    path.lineTo((baseRect.width() + tabWidth) / 2 - 1, baseRect.height() - 1 - radius);
    path.arcTo(QRectF(QPointF((baseRect.width() + tabWidth) / 2 - 1, baseRect.height() - 1 - 2 * radius), cornerSize), 180, 90);
    path.lineTo(baseRect.width() - 1, baseRect.height() - 1);

    // render
    painter->setRenderHints(QPainter::Antialiasing);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(outline);
    painter->translate(baseRect.topLeft());
    painter->drawPath(path);
}

//______________________________________________________________________________
void Helper::renderTabWidgetFrame(QPainter *painter, const QRectF &rect, const QColor &color, const QColor &outline, Corners corners) const
{
    painter->setRenderHint(QPainter::Antialiasing);

    QRectF frameRect(rect.adjusted(1, 1, -1, -1));
    qreal radius(frameRadius(PenWidth::NoPen));

    // set pen
    if (outline.isValid()) {
        painter->setPen(outline);
        frameRect = strokedRect(frameRect);
        radius = frameRadiusForNewPenWidth(radius, PenWidth::Frame);

    } else {
        painter->setPen(Qt::NoPen);
    }

    // set brush
    if (color.isValid()) {
        painter->setBrush(color);
    } else {
        painter->setBrush(Qt::NoBrush);
    }

    // render
    QPainterPath path(roundedPath(frameRect, corners, radius));
    painter->drawPath(path);
}

//______________________________________________________________________________
void Helper::renderSeparator(QPainter *painter, const QRectF &rect, const QColor &color, bool vertical) const
{
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(color);

    if (vertical) {
        painter->translate(rect.width() / 2, 0);
        painter->drawLine(rect.topLeft(), rect.bottomLeft());

    } else {
        painter->translate(0, rect.height() / 2);
        painter->drawLine(rect.topLeft(), rect.topRight());
    }
}

//______________________________________________________________________________
void Helper::renderCheckBoxBackground(QPainter *painter,
                                      const QRectF &rect,
                                      const QPalette &palette,
                                      CheckBoxState state,
                                      bool neutalHighlight,
                                      bool sunken,
                                      qreal animation) const
{
    // El Capitan: a small light box with a fine border, filled with the accent color when checked
    painter->setRenderHint(QPainter::Antialiasing, true);

    QRectF frameRect(rect);
    frameRect.adjust(3, 3, -3, -3);
    frameRect = strokedRect(frameRect);

    qreal accent = 0;
    if (state == CheckOn || state == CheckPartial) {
        accent = 1;
    } else if (state == CheckAnimated) {
        accent = animation;
    }
    const bool enabled(palette.currentColorGroup() != QPalette::Disabled);

    painter->setPen(QPen(macControlOutline(palette, accent, enabled, neutalHighlight), PenWidth::Frame));
    painter->setBrush(macControlGradient(frameRect, palette, accent, sunken, neutalHighlight));
    painter->drawRoundedRect(frameRect, Metrics::CheckBox_Radius, Metrics::CheckBox_Radius);
}

//______________________________________________________________________________
void Helper::renderCheckBox(QPainter *painter,
                            const QRectF &rect,
                            const QPalette &palette,
                            bool mouseOver,
                            CheckBoxState state,
                            CheckBoxState target,
                            bool neutalHighlight,
                            bool sunken,
                            qreal animation,
                            qreal hoverAnimation) const
{
    // El Capitan shows no hover effect
    Q_UNUSED(mouseOver)
    Q_UNUSED(neutalHighlight)
    Q_UNUSED(sunken)
    Q_UNUSED(hoverAnimation)

    painter->setRenderHint(QPainter::Antialiasing, true);

    // the mark, in the text color of the accent color it sits on
    QRectF box(rect);
    box.adjust(3, 3, -3, -3);
    const auto at = [&box](qreal x, qreal y) {
        return QPointF(box.left() + x * box.width(), box.top() + y * box.height());
    };

    QPainterPath check;
    check.moveTo(at(0.24, 0.52));
    check.lineTo(at(0.43, 0.72));
    check.lineTo(at(0.77, 0.29));

    QPainterPath dash;
    dash.moveTo(at(0.27, 0.5));
    dash.lineTo(at(0.73, 0.5));

    QPen pen(palette.color(QPalette::HighlightedText), 1.9);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter->setBrush(Qt::NoBrush);

    CheckBoxState mark(state);
    if (state == CheckAnimated) {
        mark = target;
        pen.setDashPattern({(mark == CheckPartial ? dash : check).length() * animation / pen.widthF(), 1000});
    }

    switch (mark) {
    case CheckOn:
        painter->setPen(pen);
        painter->drawPath(check);
        break;
    case CheckPartial:
        painter->setPen(pen);
        painter->drawPath(dash);
        break;
    default:
        break;
    }
}

//______________________________________________________________________________
void Helper::renderRadioButtonBackground(QPainter *painter,
                                         const QRectF &rect,
                                         const QPalette &palette,
                                         RadioButtonState state,
                                         bool neutalHighlight,
                                         bool sunken,
                                         qreal animation) const
{
    // El Capitan: a light circle with a fine border, filled with the accent color when chosen
    painter->setRenderHint(QPainter::Antialiasing, true);

    QRectF frameRect(rect);
    frameRect.adjust(2, 2, -2, -2);
    frameRect.adjust(0.5, 0.5, -0.5, -0.5);

    qreal accent = 0;
    if (state == RadioOn) {
        accent = 1;
    } else if (state == RadioAnimated) {
        accent = animation;
    }
    const bool enabled(palette.currentColorGroup() != QPalette::Disabled);

    painter->setPen(QPen(macControlOutline(palette, accent, enabled, neutalHighlight), PenWidth::Frame));
    painter->setBrush(macControlGradient(frameRect, palette, accent, sunken, neutalHighlight));
    painter->drawEllipse(frameRect);
}

//______________________________________________________________________________
void Helper::renderRadioButton(QPainter *painter,
                               const QRectF &rect,
                               const QPalette &palette,
                               bool mouseOver,
                               RadioButtonState state,
                               bool neutralHighlight,
                               bool sunken,
                               qreal animation,
                               qreal animationHover) const
{
    // El Capitan shows no hover effect
    Q_UNUSED(mouseOver)
    Q_UNUSED(neutralHighlight)
    Q_UNUSED(sunken)
    Q_UNUSED(animationHover)

    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setBrush(palette.color(QPalette::HighlightedText));
    painter->setPen(Qt::NoPen);

    // the dot, in the text color of the accent color it sits on
    QRectF frameRect(rect);
    frameRect.adjust(2, 2, -2, -2);
    const qreal radius(0.17 * std::min(frameRect.width(), frameRect.height()));
    const QPointF center(frameRect.center());

    switch (state) {
    case RadioOn:
        painter->drawEllipse(center, radius, radius);
        break;
    case RadioAnimated:
        painter->drawEllipse(center, radius * animation, radius * animation);
        break;
    default:
        break;
    }
}

//______________________________________________________________________________
void Helper::renderSliderGroove(QPainter *painter, const QRectF &rect, const QColor &fg, const QColor &bg) const
{
    // setup painter
    painter->setRenderHint(QPainter::Antialiasing, true);

    QRectF baseRect(rect);
    baseRect.adjust(0.5, 0.5, -0.5, -0.5);
    const qreal radius(0.5 * Metrics::Slider_GrooveThickness);

    // El Capitan: a thin flat groove, without a border
    if (fg.isValid()) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(KColorUtils::overlayColors(bg, fg));
        painter->drawRoundedRect(baseRect, radius, radius);
    }
}

//______________________________________________________________________________
void Helper::renderDialGroove(QPainter *painter, const QRectF &rect, const QColor &fg, const QColor &bg, qreal first, qreal last) const
{
    // setup painter
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRectF baseRect(rect);

    // content
    if (fg.isValid()) {
        const qreal penWidth(Metrics::Slider_GrooveThickness);
        const QRectF grooveRect(rect.adjusted(penWidth / 2, penWidth / 2, -penWidth / 2, -penWidth / 2));

        // setup angles
        const int angleStart(first * 180 * 16 / M_PI);
        const int angleSpan((last - first) * 180 * 16 / M_PI);
        const QPen bgPen(fg, penWidth, Qt::SolidLine, Qt::RoundCap);
        const QPen fgPen(transparentize(KColorUtils::overlayColors(bg, alphaColor(fg, 0.5)), frameIntensityBias()), penWidth - 2, Qt::SolidLine, Qt::RoundCap);

        // setup pen
        if (angleSpan != 0) {
            painter->setPen(bgPen);
            painter->setBrush(Qt::NoBrush);
            painter->drawArc(grooveRect, angleStart, angleSpan);
            painter->setPen(fgPen);
            painter->drawArc(grooveRect, angleStart, angleSpan);
        }
    }
}

//______________________________________________________________________________
void Helper::initSliderStyleOption(const QSlider *slider, QStyleOptionSlider *option) const
{
    option->initFrom(slider);
    option->subControls = QStyle::SC_None;
    option->activeSubControls = QStyle::SC_None;
    option->orientation = slider->orientation();
    option->maximum = slider->maximum();
    option->minimum = slider->minimum();
    option->tickPosition = slider->tickPosition();
    option->tickInterval = slider->tickInterval();
    option->upsideDown = (slider->orientation() == Qt::Horizontal) //
        ? (slider->invertedAppearance() != (option->direction == Qt::RightToLeft))
        : (!slider->invertedAppearance());
    option->direction = Qt::LeftToRight; // we use the upsideDown option instead
    option->sliderPosition = slider->sliderPosition();
    option->sliderValue = slider->value();
    option->singleStep = slider->singleStep();
    option->pageStep = slider->pageStep();
    if (slider->orientation() == Qt::Horizontal) {
        option->state |= QStyle::State_Horizontal;
    }
    // Can't fetch activeSubControls, because it's private API
}

//______________________________________________________________________________
QRectF Helper::pathForSliderHandleFocusFrame(QPainterPath &focusFramePath, const QRectF &rect, int hmargin, int vmargin) const
{
    // Mimics path and adjustments of renderSliderHandle
    QRectF frameRect(rect);
    frameRect.translate(hmargin, vmargin);
    frameRect.adjust(1, 1, -1, -1);
    frameRect = strokedRect(frameRect);
    focusFramePath.addEllipse(frameRect);
    frameRect.adjust(-hmargin, -vmargin, hmargin, vmargin);
    focusFramePath.addEllipse(frameRect);
    return frameRect;
}

//______________________________________________________________________________
void Helper::renderSliderHandle(QPainter *painter, const QRectF &rect, const QColor &color, const QColor &outline, const QColor &shadow, bool sunken) const
{
    // setup painter
    painter->setRenderHint(QPainter::Antialiasing, true);

    // copy rect
    QRectF frameRect(rect);
    frameRect.adjust(1, 1, -1, -1);

    // El Capitan: a light round knob with a soft shadow
    if (!sunken) {
        renderEllipseShadow(painter, frameRect, shadow);
    }

    if (outline.isValid()) {
        painter->setPen(QPen(outline, PenWidth::Frame));
        frameRect = strokedRect(frameRect);
    } else {
        painter->setPen(Qt::NoPen);
    }

    if (color.isValid()) {
        QLinearGradient gradient(frameRect.topLeft(), frameRect.bottomLeft());
        gradient.setColorAt(0, sunken ? color.darker(108) : color);
        gradient.setColorAt(1, color.darker(sunken ? 112 : 104));
        painter->setBrush(gradient);
    } else {
        painter->setBrush(Qt::NoBrush);
    }

    painter->drawEllipse(frameRect);
}

//______________________________________________________________________________
void Helper::renderProgressBarGroove(QPainter *painter, const QRectF &rect, const QColor &fg, const QColor &bg) const
{
    // setup painter
    painter->setRenderHint(QPainter::Antialiasing, true);

    QRectF baseRect(rect);
    baseRect.adjust(0.5, 0.5, -0.5, -0.5);
    const qreal radius(0.5 * Metrics::ProgressBar_Thickness);

    // El Capitan: a thin flat bar, without a border
    if (fg.isValid()) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(KColorUtils::overlayColors(bg, fg));
        painter->drawRoundedRect(baseRect, radius, radius);
    }
}

//______________________________________________________________________________
void Helper::renderProgressBarBusyContents(QPainter *painter,
                                           const QRectF &rect,
                                           const QColor &first,
                                           const QColor &second,
                                           bool horizontal,
                                           bool reverse,
                                           int progress) const
{
    // setup painter
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRectF baseRect(rect);
    const qreal radius(0.5 * Metrics::ProgressBar_Thickness);

    // setup brush
    QPixmap pixmap(horizontal ? 2 * Metrics::ProgressBar_BusyIndicatorSize : 1, horizontal ? 1 : 2 * Metrics::ProgressBar_BusyIndicatorSize);
    pixmap.fill(second);
    if (horizontal) {
        QPainter painter(&pixmap);
        painter.setBrush(first);
        painter.setPen(Qt::NoPen);

        progress %= 2 * Metrics::ProgressBar_BusyIndicatorSize;
        if (reverse) {
            progress = 2 * Metrics::ProgressBar_BusyIndicatorSize - progress - 1;
        }
        painter.drawRect(QRect(0, 0, Metrics::ProgressBar_BusyIndicatorSize, 1).translated(progress, 0));

        if (progress > Metrics::ProgressBar_BusyIndicatorSize) {
            painter.drawRect(QRect(0, 0, Metrics::ProgressBar_BusyIndicatorSize, 1).translated(progress - 2 * Metrics::ProgressBar_BusyIndicatorSize, 0));
        }

    } else {
        QPainter painter(&pixmap);
        painter.setBrush(first);
        painter.setPen(Qt::NoPen);

        progress %= 2 * Metrics::ProgressBar_BusyIndicatorSize;
        progress = 2 * Metrics::ProgressBar_BusyIndicatorSize - progress - 1;
        painter.drawRect(QRect(0, 0, 1, Metrics::ProgressBar_BusyIndicatorSize).translated(0, progress));

        if (progress > Metrics::ProgressBar_BusyIndicatorSize) {
            painter.drawRect(QRect(0, 0, 1, Metrics::ProgressBar_BusyIndicatorSize).translated(0, progress - 2 * Metrics::ProgressBar_BusyIndicatorSize));
        }
    }

    painter->setPen(Qt::NoPen);
    painter->setBrush(pixmap);
    painter->drawRoundedRect(baseRect, radius, radius);
}

//______________________________________________________________________________
void Helper::renderScrollBarHandle(QPainter *painter, const QRectF &rect, const QColor &fg, const QColor &bg) const
{
    // setup painter
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRectF baseRect(rect);
    const qreal radius(0.5 * std::min({baseRect.width(), baseRect.height(), (qreal)Metrics::ScrollBar_SliderWidth}));

    // El Capitan: a plain rounded scroller, without a border
    painter->setPen(Qt::NoPen);
    painter->setBrush(fg);
    painter->drawRoundedRect(baseRect, radius, radius);
}

//______________________________________________________________________________
void Helper::renderScrollBarBorder(QPainter *painter, const QRectF &rect, const QColor &color) const
{
    // content
    if (color.isValid()) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(color);
        painter->drawRect(rect);
    }
}

void Helper::renderStaticTabBarTab(QPainter *painter,
                                   const QRectF &rect,
                                   const QPalette &palette,
                                   const QHash<QByteArray, bool> &stateProperties,
                                   qreal animation) const
{
    bool enabled = stateProperties.value("enabled", true);
    bool hovered = stateProperties.value("hovered");
    bool selected = stateProperties.value("selected");
    bool documentMode = stateProperties.value("documentMode");
    bool north = stateProperties.value("north");
    bool south = stateProperties.value("south");
    bool west = stateProperties.value("west");
    bool east = stateProperties.value("east");
    bool isFirst = stateProperties.value("isFirst");
    bool isLast = stateProperties.value("isLast");
    bool isRightOfSelected = stateProperties.value("isRightOfSelected");
    bool animated = animation != AnimationData::OpacityInvalid;
    bool isQtQuickControl = stateProperties.value("isQtQuickControl");
    bool hasAlteredBackground = stateProperties.value("hasAlteredBackground");
    bool highlighted = stateProperties.value("highlighted");
    const auto baseColor = palette.color(QPalette::Base).darker(102);
    const auto windowColor = palette.color(QPalette::Window);

    // setup painter
    painter->setRenderHint(QPainter::Antialiasing, true);
    QRectF frameRect = rect;
    QColor bgBrush;

    if (selected) {
        if (documentMode && !isQtQuickControl && !hasAlteredBackground) {
            bgBrush = highlighted ? alphaColor(palette.color(QPalette::Highlight), frameIntensityBias()) : windowColor;
        } else {
            bgBrush = frameBackgroundColor(palette);
        }
        QColor penBrush = KColorUtils::mix(bgBrush, palette.color(QPalette::WindowText), frameIntensityBias());
        renderActiveTabBarTab(painter, frameRect, bgBrush, penBrush, stateProperties, !isFirst, !isLast);
        renderTabBarTabContentsLine(painter, tabBarTabContentsLine(frameRect, stateProperties), palette, stateProperties);

        if (highlighted) {
            renderTabBarTabHighlight(painter, frameRect, palette, stateProperties);
        }
    } else {
        // the whole tab, with the line over it; without one leave the row (or column) next to the contents to the
        // base line
        const QRectF line = tabBarTabContentsLine(frameRect, stateProperties);
        if (line.isNull()) {
            const qreal overlap = 1;
            frameRect.adjust(east ? overlap : 0, south ? overlap : 0, west ? -overlap : 0, north ? -overlap : 0);
        }

        if (hovered) {
            bgBrush = windowColor;
        } else {
            bgBrush = baseColor;
        }

        const auto hover = alphaColor(hoverColor(palette), frameIntensityBias());
        if (animated) {
            bgBrush = KColorUtils::mix(bgBrush, hover, animation);
        } else if (enabled && hovered) {
            bgBrush = hover;
        }
        painter->setRenderHint(QPainter::Antialiasing, false);
        painter->setBrush(bgBrush);
        painter->setPen(Qt::NoPen);
        painter->drawRect(snappedToDevicePixels(painter, frameRect));
        renderTabBarTabContentsLine(painter, line, palette, stateProperties);
    }

    if (!selected && !isRightOfSelected && !isFirst && (north || south)) {
        auto penColor = KColorUtils::mix(baseColor, palette.color(QPalette::WindowText), frameIntensityBias());
        QRectF lineRect = frameRect;
        lineRect.setRight(lineRect.x() + 1);

        // Back the separator with the plain tab background so neither the hover
        // nor the active fill shows through beneath it.
        painter->setBrush(baseColor);
        painter->drawRect(lineRect);

        // separator line, inset from the top and bottom
        lineRect.adjust(0, 8, 0, -8);
        painter->setBrush(penColor);
        painter->drawRect(lineRect);
    } else if (!selected && !isRightOfSelected && !isFirst && (east || west)) {
        auto penColor = KColorUtils::mix(baseColor, palette.color(QPalette::WindowText), frameIntensityBias());
        QRectF lineRect = frameRect;
        lineRect.setBottom(lineRect.y() + 1);

        // Back the separator with the plain tab background so neither the hover
        // nor the active fill shows through beneath it.
        painter->setBrush(baseColor);
        painter->drawRect(lineRect);

        // separator line, inset from the left and right
        lineRect.adjust(8, 0, -8, 0);
        painter->setBrush(penColor);
        painter->drawRect(lineRect);
    }
}

//______________________________________________________________________________
QRectF Helper::snappedToDevicePixels(const QPainter *painter, const QRectF &rect) const
{
    const QTransform transform = painter->deviceTransform();
    if (transform.type() > QTransform::TxScale || !transform.isInvertible()) {
        return rect;
    }

    const auto snap = [](qreal value) {
        return std::floor(value + 0.5);
    };
    const QRectF device = transform.mapRect(rect);
    QRectF snapped(QPointF(snap(device.left()), snap(device.top())), QPointF(snap(device.right()), snap(device.bottom())));
    snapped.setWidth(std::max<qreal>(snapped.width(), 1));
    snapped.setHeight(std::max<qreal>(snapped.height(), 1));
    return transform.inverted().mapRect(snapped);
}

//______________________________________________________________________________
QRectF Helper::hairline(const QPainter *painter, const QRectF &rect, Qt::Edge edge) const
{
    auto line = snappedToDevicePixels(painter, rect);
    const QTransform transform = painter->deviceTransform();
    const qreal width = transform.m11() > 0 ? 1 / transform.m11() : 1;
    const qreal height = transform.m22() > 0 ? 1 / transform.m22() : 1;
    switch (edge) {
    case Qt::TopEdge:
        line.setBottom(line.top() + height);
        break;
    case Qt::BottomEdge:
        line.setTop(line.bottom() - height);
        break;
    case Qt::LeftEdge:
        line.setRight(line.left() + width);
        break;
    case Qt::RightEdge:
        line.setLeft(line.right() - width);
        break;
    }
    return line;
}

//______________________________________________________________________________
void Helper::renderTabBarTabContentsLine(QPainter *painter, const QRectF &line, const QPalette &palette, const QHash<QByteArray, bool> &stateProperties) const
{
    if (line.isNull()) {
        return;
    }
    const Qt::Edge edge = stateProperties.value("south") ? Qt::TopEdge
        : stateProperties.value("west")                  ? Qt::RightEdge
        : stateProperties.value("east")                  ? Qt::LeftEdge
                                                         : Qt::BottomEdge;
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setPen(Qt::NoPen);
    painter->setBrush(tabBarLineColor(palette));
    painter->drawRect(hairline(painter, line, edge));
}

//______________________________________________________________________________
QColor Helper::tabBarLineColor(const QPalette &palette) const
{
    return KColorUtils::mix(palette.color(QPalette::Window), palette.color(QPalette::WindowText), frameIntensityBias());
}

//______________________________________________________________________________
QRectF Helper::tabBarTabContentsLine(const QRectF &rect, const QHash<QByteArray, bool> &stateProperties) const
{
    if (!stateProperties.value("contentsLine")) {
        return QRectF();
    }
    if (stateProperties.value("south")) {
        return QRectF(rect.left(), rect.top(), rect.width(), 1);
    } else if (stateProperties.value("west")) {
        return QRectF(rect.right() - 1, rect.top(), 1, rect.height());
    } else if (stateProperties.value("east")) {
        return QRectF(rect.left(), rect.top(), 1, rect.height());
    }
    return QRectF(rect.left(), rect.bottom() - 1, rect.width(), 1);
}

//______________________________________________________________________________
void Helper::renderActiveTabBarTab(QPainter *painter,
                                   const QRectF &rect,
                                   const QColor &background,
                                   const QColor &border,
                                   const QHash<QByteArray, bool> &stateProperties,
                                   bool leadingBorder,
                                   bool trailingBorder) const
{
    // square and snapped to screen pixels: it meets the toolbar above (or whatever is on the outer side)
    // without a border of its own there, and without a gap
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setPen(Qt::NoPen);
    painter->setBrush(background);
    painter->drawRect(snappedToDevicePixels(painter, rect));

    // borders only towards the neighbouring tabs
    const bool horizontal = stateProperties.value("north") || stateProperties.value("south");
    painter->setBrush(border);
    if (leadingBorder) {
        painter->drawRect(horizontal ? hairline(painter, QRectF(rect.left(), rect.top(), 1, rect.height()), Qt::LeftEdge)
                                     : hairline(painter, QRectF(rect.left(), rect.top(), rect.width(), 1), Qt::TopEdge));
    }
    if (trailingBorder) {
        painter->drawRect(horizontal ? hairline(painter, QRectF(rect.right() - 1, rect.top(), 1, rect.height()), Qt::RightEdge)
                                     : hairline(painter, QRectF(rect.left(), rect.bottom() - 1, rect.width(), 1), Qt::BottomEdge));
    }
}

//______________________________________________________________________________
void Helper::renderTabBarTabHighlight(QPainter *painter, const QRectF &rect, const QPalette &palette, const QHash<QByteArray, bool> &stateProperties) const
{
    QRectF highlightRect = rect;
    if (stateProperties.value("north") || stateProperties.value("south")) {
        highlightRect.setHeight(Metrics::TabBar_ActiveEffectSize);
    } else {
        highlightRect.setWidth(Metrics::TabBar_ActiveEffectSize);
    }
    if (stateProperties.value("south")) {
        highlightRect.moveBottom(rect.bottom());
    } else if (stateProperties.value("east")) {
        highlightRect.moveRight(rect.right());
    }
    painter->setBrush(palette.color(QPalette::Highlight));
    painter->setPen(Qt::NoPen);
    painter->drawRect(highlightRect);
}

//______________________________________________________________________________
void Helper::renderTabBarTab(QPainter *painter,
                             const QRectF &rect,
                             const QPalette &palette,
                             const QHash<QByteArray, bool> &stateProperties,
                             qreal animation) const
{
    bool enabled = stateProperties.value("enabled", true);
    bool hovered = stateProperties.value("hovered");
    bool selected = stateProperties.value("selected");
    bool documentMode = stateProperties.value("documentMode");
    bool north = stateProperties.value("north");
    bool south = stateProperties.value("south");
    bool west = stateProperties.value("west");
    bool east = stateProperties.value("east");
    bool animated = animation != AnimationData::OpacityInvalid;
    bool isQtQuickControl = stateProperties.value("isQtQuickControl");
    bool hasAlteredBackground = stateProperties.value("hasAlteredBackground");
    bool highlighted = stateProperties.value("highlighted");

    // setup painter
    painter->setRenderHint(QPainter::Antialiasing, true);
    QRectF frameRect = rect;
    QColor bgBrush;

    if (selected) {
        // overlap border
        // This covers just enough of the border, so that both the border and its
        // antialiasing effect is covered. On 100% scale it does nothing
        const qreal overlap = devicePixelRatio(painter) * devicePixelRatio(painter);
        const QRectF line = tabBarTabContentsLine(frameRect, stateProperties);
        if (line.isNull()) {
            frameRect.adjust(east ? -overlap : 0, south ? -overlap : 0, west ? overlap : 0, north ? overlap : 0);
        }

        if (documentMode && !isQtQuickControl && !hasAlteredBackground) {
            bgBrush = palette.color(QPalette::Window);
        } else {
            bgBrush = frameBackgroundColor(palette);
        }
        QColor penBrush = KColorUtils::mix(bgBrush, palette.color(QPalette::WindowText), frameIntensityBias());
        renderActiveTabBarTab(painter, frameRect, bgBrush, penBrush, stateProperties, true, true);
        renderTabBarTabContentsLine(painter, line, palette, stateProperties);

        if (highlighted) {
            renderTabBarTabHighlight(painter, frameRect, palette, stateProperties);
        }
    } else {
        // the whole tab, with the line over it; without one leave the row (or column) next to the contents to the
        // base line
        const QRectF line = tabBarTabContentsLine(frameRect, stateProperties);
        if (line.isNull()) {
            const qreal overlap = 1;
            frameRect.adjust(east ? overlap : 0, south ? overlap : 0, west ? -overlap : 0, north ? -overlap : 0);
        }

        const auto windowColor = palette.color(QPalette::Window);
        bgBrush = windowColor.darker(120);
        const auto hover = alphaColor(hoverColor(palette), 0.2);
        if (animated) {
            bgBrush = KColorUtils::mix(bgBrush, hover, animation);
        } else if (enabled && hovered && !selected) {
            bgBrush = hover;
        }
        // square and snapped to screen pixels, so that it meets the base line and the widgets around without a gap
        painter->setRenderHint(QPainter::Antialiasing, false);
        painter->setBrush(bgBrush);
        painter->setPen(Qt::NoPen);
        painter->drawRect(snappedToDevicePixels(painter, frameRect));
        renderTabBarTabContentsLine(painter, line, palette, stateProperties);
    }
}

//______________________________________________________________________________
void Helper::renderArrow(QPainter *painter, const QRectF &rect, const QColor &color, ArrowOrientation orientation) const
{
    int size = std::min({rect.toRect().width(), rect.toRect().height(), Metrics::ArrowSize});
    // No point in trying to draw if it's too small
    if (size <= 0) {
        return;
    }

    qreal penOffset = PenWidth::Symbol / 2.0;
    qreal center = size / 2.0;
    qreal maxExtent = size * 0.75;
    qreal minExtent = size / 4.0;
    qreal sizeOffset = 0;
    int remainder = size % 4;
    if (remainder == 2) {
        sizeOffset = 0.5;
    } else if (remainder == 1) {
        sizeOffset = -0.25;
    } else if (remainder == 3) {
        sizeOffset = 0.25;
    }

    QPolygonF arrow;
    switch (orientation) {
    case ArrowUp:
        arrow = QVector<QPointF>{
            {penOffset, maxExtent - penOffset - sizeOffset}, // left
            {center, minExtent - sizeOffset}, // mid
            {size - penOffset, maxExtent - penOffset - sizeOffset} // right
        };
        break;
    case ArrowDown:
        arrow = QVector<QPointF>{
            {penOffset, minExtent + penOffset + sizeOffset}, // left
            {center, maxExtent + sizeOffset}, // mid
            {size - penOffset, minExtent + penOffset + sizeOffset} // right
        };
        break;
    case ArrowLeft:
        arrow = QVector<QPointF>{
            {maxExtent - penOffset - sizeOffset, penOffset}, // top
            {minExtent - sizeOffset, center}, // mid
            {maxExtent - penOffset - sizeOffset, size - penOffset}, // bottom
        };
        break;
    case ArrowRight:
        arrow = QVector<QPointF>{
            {minExtent + penOffset + sizeOffset, penOffset}, // top
            {maxExtent + sizeOffset, center}, // mid
            {minExtent + penOffset + sizeOffset, size - penOffset}, // bottom
        };
        break;
    default:
        break;
    }

    arrow.translate(rect.x() + (rect.width() - size) / 2.0, rect.y() + (rect.height() - size) / 2.0);

    painter->save();
    painter->setRenderHints(QPainter::Antialiasing);
    painter->setBrush(Qt::NoBrush);
    QPen pen(color, PenWidth::Symbol);
    pen.setCapStyle(Qt::SquareCap);
    pen.setJoinStyle(Qt::MiterJoin);
    painter->setPen(pen);
    painter->drawPolyline(arrow);
    painter->restore();
}

//______________________________________________________________________________
void Helper::renderDecorationButton(QPainter *painter, const QRectF &rect, const QColor &color, ButtonType buttonType, bool inverted) const
{
    painter->save();
    painter->setViewport(rect.toRect());
    painter->setWindow(0, 0, 18, 18);
    painter->setRenderHints(QPainter::Antialiasing);

    // initialize pen
    QPen pen;
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::MiterJoin);

    if (inverted) {
        // render circle
        painter->setPen(Qt::NoPen);
        painter->setBrush(color);
        painter->drawEllipse(QRectF(0, 0, 18, 18));

        // take out the inner part
        painter->setCompositionMode(QPainter::CompositionMode_DestinationOut);
        painter->setBrush(Qt::NoBrush);
        pen.setColor(Qt::black);

    } else {
        painter->setBrush(Qt::NoBrush);
        pen.setColor(color);
    }

    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::MiterJoin);
    pen.setWidthF(PenWidth::Symbol * qMax(1.0, 18.0 / rect.width()));
    painter->setPen(pen);

    switch (buttonType) {
    case ButtonClose: {
        painter->drawLine(QPointF(5, 5), QPointF(13, 13));
        painter->drawLine(13, 5, 5, 13);
        break;
    }

    case ButtonMaximize: {
        painter->drawPolyline(QVector<QPointF>{QPointF(4, 11), QPointF(9, 6), QPointF(14, 11)});
        break;
    }

    case ButtonMinimize: {
        painter->drawPolyline(QVector<QPointF>{QPointF(4, 7), QPointF(9, 12), QPointF(14, 7)});
        break;
    }

    case ButtonRestore: {
        pen.setJoinStyle(Qt::RoundJoin);
        painter->setPen(pen);
        painter->drawPolygon(QVector<QPointF>{QPointF(4.5, 9), QPointF(9, 4.5), QPointF(13.5, 9), QPointF(9, 13.5)});
        break;
    }

    default:
        break;
    }

    painter->restore();
}

//______________________________________________________________________________
void Helper::renderRoundedRectShadow(QPainter *painter, const QRectF &rect, const QColor &color, qreal radius) const
{
    if (!color.isValid()) {
        return;
    }

    painter->setRenderHint(QPainter::Antialiasing, true);

    qreal adjustment = 0.5 * PenWidth::Shadow; // Translate for the pen
    QRectF shadowRect = rect.adjusted(adjustment, adjustment, -adjustment, adjustment);

    painter->setPen(QPen(color, PenWidth::Shadow));
    painter->setBrush(Qt::NoBrush);
    painter->drawRoundedRect(shadowRect, radius, radius);
}

//______________________________________________________________________________
void Helper::renderEllipseShadow(QPainter *painter, const QRectF &rect, const QColor &color) const
{
    if (!color.isValid()) {
        return;
    }

    painter->save();

    // Clipping does not improve performance here

    qreal adjustment = 0.5 * PenWidth::Shadow; // Adjust for the pen

    qreal radius = rect.width() / 2 - adjustment;

    /* The right side is offset by +0.5 for the visible part of the shadow.
     * The other sides are offset by +0.5 or -0.5 because of the pen.
     */
    QRectF shadowRect = rect.adjusted(adjustment, adjustment, adjustment, -adjustment);

    painter->translate(rect.center());
    painter->rotate(45);
    painter->translate(-rect.center());
    painter->setPen(color);
    painter->setBrush(Qt::NoBrush);
    painter->drawRoundedRect(shadowRect, radius, radius);

    painter->restore();
}

void Helper::renderViewItemPosition(QPainter *painter,
                                    const QStyleOptionViewItem::ViewItemPosition &pos,
                                    const Qt::LayoutDirection direction,
                                    const QRectF &rect,
                                    const QBrush &bg,
                                    const QColor &outline) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    QFlags<Hello::Side> sides;
    const bool reverse = direction == Qt::RightToLeft;

    switch (pos) {
    case QStyleOptionViewItem::Invalid: {
        // square: snapped to screen pixels, so that its edges are crisp and it meets the borders around it
        painter->setRenderHint(QPainter::Antialiasing, false);
        painter->setPen(Qt::NoPen);
        painter->setBrush(bg);
        const auto snapped = snappedToDevicePixels(painter, rect);
        painter->drawRect(snapped);
        if (outline.isValid() && outline != bg.color()) {
            painter->setBrush(outline);
            for (const auto edge : {Qt::TopEdge, Qt::BottomEdge, Qt::LeftEdge, Qt::RightEdge}) {
                painter->drawRect(hairline(painter, snapped, edge));
            }
        }
        painter->restore();
        return;
    }
    case QStyleOptionViewItem::Beginning:
        painter->setClipping(true);
        painter->setClipRect(rect);
        sides = SideTop | SideBottom | (reverse ? SideRight : SideLeft);
        break;
    case QStyleOptionViewItem::Middle:;
        sides = SideTop | SideBottom;
        break;
    case QStyleOptionViewItem::End:
        painter->setClipping(true);
        painter->setClipRect(rect);
        sides = SideTop | SideBottom | (reverse ? SideLeft : SideRight);
        break;
    case QStyleOptionViewItem::OnlyOne:
        sides = SideTop | SideBottom | SideLeft | SideRight;
        break;
    }
    renderFocusRect(painter, rect, bg, outline, sides);
    painter->restore();
}

//______________________________________________________________________________
bool Helper::isX11()
{
    static const bool s_isX11 = KWindowSystem::isPlatformX11();
    return s_isX11;
}

//______________________________________________________________________________
bool Helper::isWayland()
{
    static const bool s_isWayland = KWindowSystem::isPlatformWayland();
    return s_isWayland;
}

//______________________________________________________________________________
QRectF Helper::strokedRect(const QRectF &rect, const qreal penWidth) const
{
    /* With a pen stroke width of 1, the rectangle should have each of its
     * sides moved inwards by half a pixel. This allows the stroke to be
     * pixel perfect instead of blurry from sitting between pixels and
     * prevents the rectangle with a stroke from becoming larger than the
     * original size of the rectangle.
     */
    qreal adjustment = 0.5 * penWidth;
    return rect.adjusted(adjustment, adjustment, -adjustment, -adjustment);
}

QMargins Helper::itemViewItemMargins(const QStyleOptionViewItem *option) const
{
    QMargins margins(Metrics::ItemView_ItemMarginLeft, Metrics::ItemView_ItemMarginTop, Metrics::ItemView_ItemMarginRight, Metrics::ItemView_ItemMarginBottom);
    if (!option) {
        return margins;
    }

    const QFrame *frame = qobject_cast<const QFrame *>(option->widget);
    const QAbstractItemView *abstractItemView = qobject_cast<const QAbstractItemView *>(option->widget);

    const bool isFirst = option->index.row() == 0;
    const bool hasFrame = frame && frame->frameShape() == QFrame::StyledPanel;
    const bool reverse = option->direction == Qt::RightToLeft;

    if (isFirst) {
        margins.setTop(Metrics::ItemView_FirstItemTopMarginHeight);
    }

    // Hello frame has one extra white pixel
    if (hasFrame) {
        margins -= {1, isFirst ? 1 : 0, 1, 0};
    }

    // If a treeview wants to show the highlight separate for each column, always draw rounded borders
    // if (tree && !tree->allColumnsShowFocus()) {
    if (abstractItemView && abstractItemView->selectionBehavior() != QAbstractItemView::SelectRows) {
        return margins;
    }

    if ((reverse && option->viewItemPosition == QStyleOptionViewItem::End) || (!reverse && option->viewItemPosition == QStyleOptionViewItem::Beginning)
        || option->viewItemPosition == QStyleOptionViewItem::Middle) {
        margins.setRight(0);
    }
    if ((reverse && option->viewItemPosition == QStyleOptionViewItem::Beginning) || (!reverse && option->viewItemPosition == QStyleOptionViewItem::End)
        || option->viewItemPosition == QStyleOptionViewItem::Middle) {
        margins.setLeft(0);
    }

    return margins;
}

//______________________________________________________________________________
QMargins Helper::itemViewSelectionMargins(const QStyleOptionViewItem *option) const
{
    auto margins = itemViewItemMargins(option);

    // sidebars (Dolphin's places, those of the file dialogs, KPageView's list): the selection reaches from one
    // border of the panel to the other, like in El Capitan's sidebars; the contents stay where they are
    if (option && option->widget
        && (option->widget->inherits("KFilePlacesView") || option->widget->property(PropertyNames::sidePanelView).toBool())) {
        margins.setLeft(0);
        margins.setRight(0);
    }
    return margins;
}

//______________________________________________________________________________
QPainterPath Helper::roundedPath(const QRectF &rect, Corners corners, qreal radius) const
{
    QPainterPath path;

    // simple cases
    if (corners == 0) {
        path.addRect(rect);
        return path;
    }

    if (corners == AllCorners) {
        path.addRoundedRect(rect, radius, radius);
        return path;
    }

    const QSizeF cornerSize(2 * radius, 2 * radius);

    // rotate counterclockwise
    // top left corner
    if (corners & CornerTopLeft) {
        path.moveTo(rect.topLeft() + QPointF(radius, 0));
        path.arcTo(QRectF(rect.topLeft(), cornerSize), 90, 90);

    } else {
        path.moveTo(rect.topLeft());
    }

    // bottom left corner
    if (corners & CornerBottomLeft) {
        path.lineTo(rect.bottomLeft() - QPointF(0, radius));
        path.arcTo(QRectF(rect.bottomLeft() - QPointF(0, 2 * radius), cornerSize), 180, 90);

    } else {
        path.lineTo(rect.bottomLeft());
    }

    // bottom right corner
    if (corners & CornerBottomRight) {
        path.lineTo(rect.bottomRight() - QPointF(radius, 0));
        path.arcTo(QRectF(rect.bottomRight() - QPointF(2 * radius, 2 * radius), cornerSize), 270, 90);

    } else {
        path.lineTo(rect.bottomRight());
    }

    // top right corner
    if (corners & CornerTopRight) {
        path.lineTo(rect.topRight() + QPointF(0, radius));
        path.arcTo(QRectF(rect.topRight() - QPointF(2 * radius, 0), cornerSize), 0, 90);

    } else {
        path.lineTo(rect.topRight());
    }

    path.closeSubpath();
    return path;
}

//________________________________________________________________________________________________________
bool Helper::compositingActive() const
{
    if (isX11()) {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        return KWindowSystem::compositingActive();
#elif __has_include(<KX11Extras>)
        return KX11Extras::compositingActive();
#endif
    }

    return true;
}

//____________________________________________________________________
bool Helper::hasAlphaChannel(const QWidget *widget) const
{
    return compositingActive() && widget && widget->testAttribute(Qt::WA_TranslucentBackground);
}

//______________________________________________________________________________________

QPixmap Helper::coloredIcon(const QIcon &icon, const QPalette &palette, const QSize &size, qreal devicePixelRatio, QIcon::Mode mode, QIcon::State state)
{
    const QPalette activePalette = KIconLoader::global()->customPalette();
    const bool changePalette = activePalette != palette;
    if (changePalette) {
        KIconLoader::global()->setCustomPalette(palette);
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPixmap pixmap = icon.pixmap(size, devicePixelRatio, mode, state);
#else
    Q_UNUSED(devicePixelRatio);
    const QPixmap pixmap = icon.pixmap(size, mode, state);
#endif
    if (changePalette) {
        if (activePalette == QPalette()) {
            KIconLoader::global()->resetPalette();
        } else {
            KIconLoader::global()->setCustomPalette(activePalette);
        }
    }
    return pixmap;
}

bool Helper::shouldDrawToolsArea(const QWidget *widget) const
{
    if (!widget) {
        return false;
    }
    static bool isAuto = false;
    static QString borderSize;
    if (!_cachedAutoValid) {
        KConfigGroup kdecorationGroup(_kwinConfig->group(QStringLiteral("org.kde.kdecoration2")));
        isAuto = kdecorationGroup.readEntry("BorderSizeAuto", true);
        borderSize = kdecorationGroup.readEntry("BorderSize", "Normal");
        _cachedAutoValid = true;
    }
    if (isAuto) {
        auto window = widget->window();
        if (qobject_cast<const QDialog *>(widget)) {
            return true;
        }
        if (window) {
            auto handle = window->windowHandle();
            if (handle) {
                auto toolbar = qobject_cast<const QToolBar *>(widget);
                if (toolbar) {
                    if (toolbar->isFloating()) {
                        return false;
                    }
                }
                return true;
            }
        } else {
            return false;
        }
    }
    if (borderSize != "None" && borderSize != "NoSides") {
        return false;
    }
    return true;
}

Qt::Edges Helper::menuSeamlessEdges(const QWidget *widget)
{
    if (widget) {
        auto edges = widget->property(PropertyNames::menuSeamlessEdges).value<Qt::Edges>();
        // Fallback to older property
        if (edges == Qt::Edges() && widget->property(PropertyNames::isTopMenu).toBool()) {
            edges = Qt::TopEdge;
        }
        return edges;
    }
    return Qt::Edges();
}

qreal Helper::devicePixelRatio(QPainter *painter) const
{
    return painter->device() ? painter->device()->devicePixelRatioF() : qApp->devicePixelRatio();
}
}
