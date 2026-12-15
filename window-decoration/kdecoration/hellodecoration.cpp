/*
* Copyright 2014  Martin Gräßlin <mgraesslin@kde.org>
* Copyright 2014  Hugo Pereira Da Costa <hugo.pereira@free.fr>
* Copyright 2018  Vlad Zagorodniy <vladzzag@gmail.com>
* Copyright 2019  Richard Kung <ranmak@gmail.com>
*
* This program is free software; you can redistribute it and/or
* modify it under the terms of the GNU General Public License as
* published by the Free Software Foundation; either version 2 of
* the License or (at your option) version 3 or any later version
* accepted by the membership of KDE e.V. (or its successor approved
* by the membership of KDE e.V.), which shall act as a proxy
* defined in Section 14 of version 3 of the license.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "hellodecoration.h"

#include "hello.h"
#include "hellosettingsprovider.h"

#include "hellobutton.h"

#include "helloboxshadowrenderer.h"

#include <KDecoration3/DecoratedWindow>
#include <KDecoration3/DecorationButtonGroup>
#include <KDecoration3/DecorationSettings>
#include <KDecoration3/DecorationShadow>

#include <KColorScheme>
#include <KConfigGroup>
#include <KColorUtils>
#include <KSharedConfig>
#include <KPluginFactory>

#include <QPainter>
#include <QHash>
#include <QHoverEvent>
#include <QPainterPath>
#include <QTimer>
#include <QDebug>

#include <algorithm>
#include <cmath>

K_PLUGIN_FACTORY_WITH_JSON(
    HelloDecoFactory,
    "hello.json",
    registerPlugin<Hello::Decoration>();
    registerPlugin<Hello::Button>();
)



namespace
{
    struct ShadowParams {
        ShadowParams()
            : offset(QPoint(0, 0))
            , radius(0)
            , opacity(0) {}

        ShadowParams(const QPoint &offset, int radius, qreal opacity)
            : offset(offset)
            , radius(radius)
            , opacity(opacity) {}

        QPoint offset;
        int radius;
        qreal opacity;
    };

    struct CompositeShadowParams {
        CompositeShadowParams() = default;

        CompositeShadowParams(
                const QPoint &offset,
                const ShadowParams &shadow1,
                const ShadowParams &shadow2)
            : offset(offset)
            , shadow1(shadow1)
            , shadow2(shadow2) {}

        bool isNone() const {
            return qMax(shadow1.radius, shadow2.radius) == 0;
        }

        QPoint offset;
        ShadowParams shadow1;
        ShadowParams shadow2;
    };

    const CompositeShadowParams s_shadowParams[] = {
        // None
        CompositeShadowParams(),
        // Small
        CompositeShadowParams(
            QPoint(0, 12),
            ShadowParams(QPoint(0, 0), 16, 1),
            ShadowParams(QPoint(0, -6), 8, 0.4)),
        // Medium
        CompositeShadowParams(
            QPoint(0, 16),
            ShadowParams(QPoint(0, 0), 32, 0.9),
            ShadowParams(QPoint(0, -8), 16, 0.3)),
        // Large
        CompositeShadowParams(
            QPoint(0, 24),
            ShadowParams(QPoint(0, 0), 48, 0.8),
            ShadowParams(QPoint(0, -12), 24, 0.2)),
        // Very large
        CompositeShadowParams(
            QPoint(0, 48),
            ShadowParams(QPoint(0, 0), 64, 0.7),
            ShadowParams(QPoint(0, -24), 32, 0.1)),
    };

    //* rounded rect with an own radius per corner, radii are clamped to fit the rect
    QPainterPath roundedRectPath(const QRectF &rect, qreal topLeft, qreal topRight, qreal bottomRight, qreal bottomLeft)
    {
        const qreal maxRadius = std::min(rect.width(), rect.height())/2;
        const auto fit = [maxRadius](qreal radius) { return std::clamp(radius, 0.0, std::max(maxRadius, 0.0)); };
        topLeft = fit(topLeft);
        topRight = fit(topRight);
        bottomRight = fit(bottomRight);
        bottomLeft = fit(bottomLeft);

        QPainterPath path;
        path.moveTo(rect.left() + topLeft, rect.top());
        path.lineTo(rect.right() - topRight, rect.top());
        if (topRight > 0) path.arcTo(QRectF(rect.right() - 2*topRight, rect.top(), 2*topRight, 2*topRight), 90, -90);
        path.lineTo(rect.right(), rect.bottom() - bottomRight);
        if (bottomRight > 0) path.arcTo(QRectF(rect.right() - 2*bottomRight, rect.bottom() - 2*bottomRight, 2*bottomRight, 2*bottomRight), 0, -90);
        path.lineTo(rect.left() + bottomLeft, rect.bottom());
        if (bottomLeft > 0) path.arcTo(QRectF(rect.left(), rect.bottom() - 2*bottomLeft, 2*bottomLeft, 2*bottomLeft), 270, -90);
        path.lineTo(rect.left(), rect.top() + topLeft);
        if (topLeft > 0) path.arcTo(QRectF(rect.left(), rect.top(), 2*topLeft, 2*topLeft), 180, -90);
        path.closeSubpath();
        return path;
    }

    inline CompositeShadowParams lookupShadowParams(int size)
    {
        switch (size) {
        case Hello::InternalSettings::ShadowNone:
            return s_shadowParams[0];
        case Hello::InternalSettings::ShadowSmall:
            return s_shadowParams[1];
        case Hello::InternalSettings::ShadowMedium:
            return s_shadowParams[2];
        case Hello::InternalSettings::ShadowLarge:
            return s_shadowParams[3];
        case Hello::InternalSettings::ShadowVeryLarge:
            return s_shadowParams[4];
        default:
            // Fallback to the Large size.
            return s_shadowParams[3];
        }
    }
}

namespace Hello
{

    using KDecoration3::ColorRole;
    using KDecoration3::ColorGroup;

    //________________________________________________________________
    static int g_sDecoCount = 0;

    // shadows are shared between all decorations that need the same one
    static QHash<QString, std::shared_ptr<KDecoration3::DecorationShadow>> g_shadowCache;

    //________________________________________________________________
    Decoration::Decoration(QObject *parent, const QVariantList &args)
        : KDecoration3::Decoration(parent, args)
        , m_animation( new QPropertyAnimation( this ) )
        , m_sampledFade( new QVariantAnimation( this ) )
    {
        g_sDecoCount++;

        m_sampledFade->setStartValue( 0.0 );
        m_sampledFade->setEndValue( 1.0 );
        m_sampledFade->setEasingCurve( QEasingCurve::InOutQuad );
        connect( m_sampledFade, &QVariantAnimation::valueChanged, this, [this]() { update(); } );
    }

    //________________________________________________________________
    Decoration::~Decoration()
    {
        g_sDecoCount--;
        if (g_sDecoCount == 0) {
            // last deco destroyed, clean up shadow
            g_shadowCache.clear();
        }

    }

    //________________________________________________________________
    void Decoration::setOpacity( qreal value )
    {
        if( m_opacity == value ) return;
        m_opacity = value;
        update();
    }

    //________________________________________________________________
    QColor Decoration::titleBarColor() const
    {
        auto c = window();
        if( hideTitleBar() ) return c->color( ColorGroup::Inactive, ColorRole::TitleBar );
        
        // if user specified a custom color per window
        else if ( customColorBoxEx() )
        {
            return m_internalSettings->customColorSelectEx();
        }
        /*
        the window's own titlebar color, from a color scheme the app picked for it: the active one,
        also while the window is inactive. Such a scheme matches the titlebar to the app's own chrome
        (the purple of a private browser window), which does not darken when the window loses focus.
        */
        else if ( m_hasOwnTitleBarColors ) return c->color( ColorGroup::Active, ColorRole::TitleBar );
        // fading to a color taken from the window contents, or back from one
        else if ( wantsSampledTitleBarColor() && m_sampledFade->state() == QAbstractAnimation::Running )
        {
            const QColor to = m_sampledTitleBarColor.isValid() ? m_sampledTitleBarColor : unsampledTitleBarColor();
            return KColorUtils::mix( m_sampledFadeFrom, to, m_sampledFade->currentValue().toReal() );
        }
        // if the color was taken from the window contents
        else if ( useSampledTitleBarColor() ) return m_sampledTitleBarColor;
        else return unsampledTitleBarColor();
    }

    //________________________________________________________________
    QColor Decoration::unsampledTitleBarColor() const
    {
        auto c = window();

        // if users want to specify their own color values
        if ( m_internalSettings->customColorBox() )
        {
            return m_internalSettings->customColorSelect();
        }
        // if one of the automatic settings is used
        else switch( m_internalSettings->matchTitleBarColor() )
        {
            default:
            case 0:
                // get titlebar color as specified by the color scheme
                return schemeTitleBarColor();
            case 1:
                // use window color as titlebar color
                return c->palette().color(QPalette::Window);
        }
    }

    //________________________________________________________________
    QColor Decoration::schemeTitleBarColor() const
    {
        auto c = window();
        if( m_animation->state() == QPropertyAnimation::Running )
        {
            return KColorUtils::mix(
                c->color( ColorGroup::Inactive, ColorRole::TitleBar ),
                c->color( ColorGroup::Active, ColorRole::TitleBar ),
                m_opacity );
        } else return c->color( c->isActive() ? ColorGroup::Active : ColorGroup::Inactive, ColorRole::TitleBar );
    }

    //________________________________________________________________
    void Decoration::updateOwnTitleBarColors()
    {
        /*
        KDecoration does not say whether a window has a color scheme of its own: compare its titlebar
        color with the desktop's color scheme. KWin takes the titlebar color from the scheme's header
        colors, or from its window manager colors in older schemes: matching either is the desktop's.
        Read the desktop's scheme afresh, as this runs when a scheme changes.
        */
        const KSharedConfig::Ptr config = KSharedConfig::openConfig( QStringLiteral( "kdeglobals" ) );
        config->reparseConfiguration();
        const QColor header = KColorScheme( QPalette::Active, KColorScheme::Header, config ).background().color();
        const QColor wm = KConfigGroup( config, QStringLiteral( "WM" ) ).readEntry( "activeBackground", QColor() );

        const auto similar = []( const QColor &a, const QColor &b )
        {
            return b.isValid()
                && std::abs( a.red() - b.red() ) <= 1
                && std::abs( a.green() - b.green() ) <= 1
                && std::abs( a.blue() - b.blue() ) <= 1;
        };

        const QColor titleBar = window()->color( ColorGroup::Active, ColorRole::TitleBar );
        const bool own = titleBar.isValid() && !similar( titleBar, header ) && !similar( titleBar, wm );
        if( own == m_hasOwnTitleBarColors ) return;

        m_hasOwnTitleBarColors = own;
        update();
    }

    //________________________________________________________________
    QColor Decoration::outlineColor() const
    {
        // despite the function's name, this is the titlebar separator
        auto c( window() );
        if( ( !m_internalSettings->drawTitleBarSeparator() && invertSeparator() ) || ( m_internalSettings->drawTitleBarSeparator() && !invertSeparator() ) ){
            if( c->isActive() ) return titleBarColor().lighter(70);
            else return titleBarColor().lighter(85);
        } else { 
            return QColor(); 
        }
    }

    //________________________________________________________________
    QColor Decoration::fontColor() const
    {
        const QRgb brightFont = 0xFFFFFFFF;
        QColor color = ( this->titleBarColor() );
        int y = 0.2126*color.red()+0.7152*color.green()+0.0722*color.blue();
        QColor newFont ( forceBrightFonts() ? brightFont : y > 128 ? color.lighter(40) : brightFont );
        auto c = window();

        // a light or dark font for the titlebar color, unless it is the color scheme's, which has its own font color
        const bool computedFont = customColorBoxEx()
            || ( !m_hasOwnTitleBarColors && ( m_internalSettings->matchTitleBarColor() || useSampledTitleBarColor() ) );
        if( m_animation->state() == QPropertyAnimation::Running )
        {
            if ( computedFont ){
                return KColorUtils::mix(
                    forceBrightFonts() ? color.lighter(140) : y > 128 ? newFont.lighter(140) : color.lighter(140),
                    newFont,
                    m_opacity );
            } else {
                return KColorUtils::mix(
                    c->color(ColorGroup::Inactive, ColorRole::Foreground ),
                    c->color(ColorGroup::Active, ColorRole::Foreground ),
                    m_opacity );
            }
        } else {
            if ( computedFont ){
                return c->isActive() ? newFont : forceBrightFonts() ? color.lighter(140) : y > 128 ? newFont.lighter(140) : color.lighter(140);
            } else {
                return  c->color( c->isActive() ? ColorGroup::Active : ColorGroup::Inactive, ColorRole::Foreground );

            }
        }

    }

    //________________________________________________________________
    bool Decoration::wantsSampledTitleBarColor() const
    {
        // a per window color always wins, and there is nothing to color without a titlebar;
        // nor is there for a window with its own titlebar colors
        return m_internalSettings && m_internalSettings->titleBarColorFromWindow()
            && !m_internalSettings->hideTitleBar() && !customColorBoxEx() && !m_hasOwnTitleBarColors;
    }

    //________________________________________________________________
    QColor Decoration::schemeWindowColor() const
    { return window()->palette().color( QPalette::Window ); }

    //________________________________________________________________
    QColor Decoration::schemeViewColor() const
    { return window()->palette().color( QPalette::Base ); }

    //________________________________________________________________
    void Decoration::setSampledTitleBarColor( const QColor &color )
    {
        // repaint when the titlebar showed the sample, or a fade that now jumps to its end
        const bool wasFading = m_sampledFade->state() == QAbstractAnimation::Running;
        const bool wasShown = wasFading || useSampledTitleBarColor();
        m_sampledFade->stop();
        if( m_sampledTitleBarColor == color )
        {
            if( wasFading ) update();
            return;
        }

        m_sampledTitleBarColor = color;
        if( wasShown || useSampledTitleBarColor() ) update();
    }

    //________________________________________________________________
    void Decoration::fadeToSampledTitleBarColor( const QColor &color )
    {
        if( m_sampledTitleBarColor == color ) return;

        // fade from whatever the titlebar shows now: the color scheme's, or a previous sample, or mid fade,
        // to the sample, or to the usual color when the sample is dropped
        const QColor from = titleBarColor();
        const QColor to = color.isValid() ? color : unsampledTitleBarColor();
        if( !m_internalSettings->animationsEnabled() || !wantsSampledTitleBarColor() || from == to )
        {
            setSampledTitleBarColor( color );
            return;
        }

        m_sampledFade->stop();
        m_sampledFadeFrom = from;
        m_sampledTitleBarColor = color;
        m_sampledFade->setDuration( m_internalSettings->animationsDuration() );
        m_sampledFade->start();
    }

    //________________________________________________________________
    bool Decoration::useSampledTitleBarColor() const
    { return m_sampledTitleBarColor.isValid() && wantsSampledTitleBarColor(); }

    //________________________________________________________________
    bool Decoration::init()
    {
        auto c = window();

        // active state change animation
        m_animation->setStartValue( 0.0 );
        m_animation->setEndValue( 1.0 );
        m_animation->setTargetObject( this );
        m_animation->setPropertyName( "opacity" );
        m_animation->setEasingCurve( QEasingCurve::InOutQuad );

        reconfigure();
        updateTitleBar();
        auto s = settings();
        connect(s.get(), &KDecoration3::DecorationSettings::borderSizeChanged, this, &Decoration::recalculateBorders);

        // a change in font might cause the borders to change
        connect(s.get(), &KDecoration3::DecorationSettings::fontChanged, this, &Decoration::recalculateBorders);
        connect(s.get(), &KDecoration3::DecorationSettings::spacingChanged, this, &Decoration::recalculateBorders);

        // buttons
        connect(s.get(), &KDecoration3::DecorationSettings::spacingChanged, this, &Decoration::updateButtonsGeometryDelayed);
        connect(s.get(), &KDecoration3::DecorationSettings::decorationButtonsLeftChanged, this, &Decoration::updateButtonsGeometryDelayed);
        connect(s.get(), &KDecoration3::DecorationSettings::decorationButtonsRightChanged, this, &Decoration::updateButtonsGeometryDelayed);

        // full reconfiguration
        connect(s.get(), &KDecoration3::DecorationSettings::reconfigured, this, &Decoration::reconfigure);
        connect(s.get(), &KDecoration3::DecorationSettings::reconfigured, SettingsProvider::self(), &SettingsProvider::reconfigure, Qt::UniqueConnection );
        connect(s.get(), &KDecoration3::DecorationSettings::reconfigured, this, &Decoration::updateButtonsGeometryDelayed);

        connect(c, &KDecoration3::DecoratedWindow::adjacentScreenEdgesChanged, this, &Decoration::recalculateBorders);
        connect(c, &KDecoration3::DecoratedWindow::maximizedHorizontallyChanged, this, &Decoration::recalculateBorders);
        connect(c, &KDecoration3::DecoratedWindow::maximizedVerticallyChanged, this, &Decoration::recalculateBorders);
        connect(c, &KDecoration3::DecoratedWindow::shadedChanged, this, &Decoration::recalculateBorders);
        connect(c, &KDecoration3::DecoratedWindow::captionChanged, this, 
            [this]()
            {
                // update the caption area
                update(titleBar());
            }
        );

        connect(c, &KDecoration3::DecoratedWindow::activeChanged, this, &Decoration::updateAnimationState);
        connect(c, &KDecoration3::DecoratedWindow::widthChanged, this, &Decoration::updateTitleBar);
        connect(c, &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::updateTitleBar);
        connect(c, &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::setOpaque);

        connect(c, &KDecoration3::DecoratedWindow::widthChanged, this, &Decoration::updateButtonsGeometry);
        connect(c, &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::updateButtonsGeometry);
        connect(c, &KDecoration3::DecoratedWindow::adjacentScreenEdgesChanged, this, &Decoration::updateButtonsGeometry);
        connect(c, &KDecoration3::DecoratedWindow::shadedChanged, this, &Decoration::updateButtonsGeometry);
 
        connect(c, &KDecoration3::DecoratedWindow::activeChanged, this, &Decoration::createShadow);
        connect(c, &KDecoration3::DecoratedWindow::shadedChanged, this, &Decoration::createShadow);

        // the corner radius may differ between active and inactive windows when it follows the rounded corners effect
        connect(c, &KDecoration3::DecoratedWindow::activeChanged, this, &Decoration::recalculateBorders);
        connect(c, &KDecoration3::DecoratedWindow::paletteChanged, this, &Decoration::createShadow);

        // a new color scheme may be the window's own, and usually changes the window contents too
        updateOwnTitleBarColors();
        m_sampledPalette = c->palette();
        m_wantedSample = wantsSampledTitleBarColor();
        connect(c, &KDecoration3::DecoratedWindow::paletteChanged, this,
            [this]()
            {
                updateOwnTitleBarColors();

                // KWin also tells about a palette that stayed the same
                const bool wanted = m_wantedSample;
                m_wantedSample = wantsSampledTitleBarColor();
                const QPalette palette = window()->palette();
                if( m_wantedSample && ( !wanted || palette != m_sampledPalette ) ) Q_EMIT sampledTitleBarColorRequested();
                m_sampledPalette = palette;
            }
        );

        // keep titlebar and buttons in sync with the borders
        connect(this, &KDecoration3::Decoration::bordersChanged, this, &Decoration::updateTitleBar);
        connect(this, &KDecoration3::Decoration::bordersChanged, this, &Decoration::updateButtonsGeometry);

        createButtons();
        createShadow();
        return true;
    }

    //________________________________________________________________
    void Decoration::setButtonHovered( bool value )
    {
        if ( m_buttonHovered == value ) return;
        m_buttonHovered = value;
        Q_EMIT buttonHoveredChanged();
    }

    //________________________________________________________________
    void Decoration::hoverMoveEvent(QHoverEvent *event)
    {
        if (objectName() != QLatin1String("applet-window-buttons")){
            const bool groupContains = m_leftButtons->geometry().contains(event->position()) || m_rightButtons->geometry().contains(event->position());
            bool buttonContains = m_buttonHovered;
            if (groupContains && !m_buttonHovered){
                buttonContains = !( m_leftButtons->buttons().isEmpty() && m_rightButtons->buttons().isEmpty() );
        }

            setButtonHovered(groupContains && buttonContains);
        }
        KDecoration3::Decoration::hoverMoveEvent(event);
    }

    //________________________________________________________________
    void Decoration::hoverLeaveEvent(QHoverEvent *event)
    {
        // leaving the decoration straight from a button leaves the button group too
        if (objectName() != QLatin1String("applet-window-buttons")) setButtonHovered(false);
        KDecoration3::Decoration::hoverLeaveEvent(event);
    }

    //________________________________________________________________
    void Decoration::updateTitleBar()
    {
        auto s = settings();
        auto c = window();
        const bool maximized = isMaximized();
        const int width =  maximized ? c->width() : c->width() - 2*s->smallSpacing()*customButtonMargin();
        const int height = maximized ? borderTop() : borderTop() - s->smallSpacing()*customTitleBarHeight();
        const int x = maximized ? 0 : s->smallSpacing()*customButtonMargin();
        const int y = maximized ? 0 : s->smallSpacing()*customTitleBarHeight();
        setTitleBar(QRectF(x, y, width, height));
    }

    //________________________________________________________________
    void Decoration::updateAnimationState()
    {
        if( m_internalSettings->animationsEnabled() )
        {

            auto c = window();
            m_animation->setDirection( c->isActive() ? QPropertyAnimation::Forward : QPropertyAnimation::Backward );
            if( m_animation->state() != QPropertyAnimation::Running ) m_animation->start();

        } else {

            update();

        }
    }

    //________________________________________________________________
    int Decoration::borderSize(bool bottom) const
    {
        const int baseSize = settings()->smallSpacing();
        if( m_internalSettings && (m_internalSettings->mask() & BorderSize ) )
        {
            switch (m_internalSettings->borderSize()) {
                case InternalSettings::BorderNone: return 0;
                default:
                case InternalSettings::BorderNoSides: return bottom ? qMax(4, baseSize) : 0;
                case InternalSettings::BorderTiny: return bottom ? qMax(4, baseSize) : baseSize;
                case InternalSettings::BorderNormal: return baseSize*2;
                case InternalSettings::BorderLarge: return baseSize*3;
                case InternalSettings::BorderVeryLarge: return baseSize*4;
                case InternalSettings::BorderHuge: return baseSize*5;
                case InternalSettings::BorderVeryHuge: return baseSize*6;
                case InternalSettings::BorderOversized: return baseSize*10;
            }

        } else {

            switch (settings()->borderSize()) {
                case KDecoration3::BorderSize::None: return 0;
                default:
                case KDecoration3::BorderSize::NoSides: return bottom ? qMax(4, baseSize) : 0;
                case KDecoration3::BorderSize::Tiny: return bottom ? qMax(4, baseSize) : baseSize;
                case KDecoration3::BorderSize::Normal: return baseSize*2;
                case KDecoration3::BorderSize::Large: return baseSize*3;
                case KDecoration3::BorderSize::VeryLarge: return baseSize*4;
                case KDecoration3::BorderSize::Huge: return baseSize*5;
                case KDecoration3::BorderSize::VeryHuge: return baseSize*6;
                case KDecoration3::BorderSize::Oversized: return baseSize*10;

            }

        }
    }

    //________________________________________________________________
    void Decoration::reconfigure()
    {

        m_internalSettings = SettingsProvider::self()->internalSettings( this );

        // animation
        m_animation->setDuration( m_internalSettings->animationsDuration() );

        // borders
        recalculateBorders();

        // shadow
        createShadow();

        /*
        titlebar color taken from the window contents: sample again when it was just switched on, or
        the borders moved, which decide which part of the window is below the titlebar. KWin reloads
        the settings for all kinds of changes, often while nothing here changed.
        */
        const bool wanted = m_wantedSample;
        m_wantedSample = wantsSampledTitleBarColor();
        if( m_wantedSample && ( !wanted || borders() != m_sampledBorders ) ) Q_EMIT sampledTitleBarColorRequested();
        else if( !m_wantedSample ) m_sampledTitleBarColor = QColor();
        m_sampledBorders = borders();
        update();

    }

    //________________________________________________________________
    void Decoration::recalculateBorders()
    {
        auto c = window();
        auto s = settings();

        // left, right and bottom borders
        const int left   = isLeftEdge() ? 0 : borderSize();
        const int right  = isRightEdge() ? 0 : borderSize();
        const int bottom = (c->isShaded() || isBottomEdge()) ? 0 : borderSize(true);

        int top = 0;
        if( hideTitleBar() ) top = bottom;
        else {

            QFontMetrics fm(s->font());
            top += qMax(fm.height(), buttonHeight() );

            // padding below
            // extra pixel is used for the active window outline
            const int baseSize = s->smallSpacing();
            top += baseSize*customTitleBarHeight() + 1;

            // padding above
            top += baseSize*customTitleBarHeight();

        }

        setBorders(QMarginsF(left, top, right, bottom));

        // extended sizes
        const int extSize = s->largeSpacing();
        int extSides = 0;
        int extBottom = 0;
        if( hasNoBorders() )
        {
            extSides = extSize;
            extBottom = extSize;

        } else if( hasNoSideBorders() ) {

            extSides = extSize;

        }

        setResizeOnlyBorders(QMarginsF(extSides, 0, extSides, extBottom));

        /*
        tell KWin how to round the corners of the window contents, where the decoration
        does not paint anything itself. This is what the old helloshaders effect was for.
        The top corners only need it when there is no titlebar to cover them.
        */
        const qreal radius = customRadius();
        const bool roundBottom = hasNoBorders() && !c->isShaded() && !isBottomEdge();
        const bool roundTop = hideTitleBar() && hasNoBorders() && !isTopEdge();
        setBorderRadius( KDecoration3::BorderRadius(
            ( roundTop && !isLeftEdge() ) ? radius : 0,
            ( roundTop && !isRightEdge() ) ? radius : 0,
            ( roundBottom && !isRightEdge() ) ? radius : 0,
            ( roundBottom && !isLeftEdge() ) ? radius : 0 ) );
    }

    //________________________________________________________________
    void Decoration::createButtons()
    {
        m_leftButtons = new KDecoration3::DecorationButtonGroup(KDecoration3::DecorationButtonGroup::Position::Left, this, &Button::create);
        m_rightButtons = new KDecoration3::DecorationButtonGroup(KDecoration3::DecorationButtonGroup::Position::Right, this, &Button::create);
        updateButtonsGeometry();
    }

    //________________________________________________________________
    void Decoration::updateButtonsGeometryDelayed()
    { QTimer::singleShot( 0, this, &Decoration::updateButtonsGeometry ); }

    //________________________________________________________________
    void Decoration::updateButtonsGeometry()
    {
        const auto s = settings();

        // adjust button position
        const int bHeight = captionHeight() + (isTopEdge() ? s->smallSpacing()*customTitleBarHeight():0);
        const int bWidth = buttonHeight();
        const int verticalOffset = (isTopEdge() ? s->smallSpacing()*customTitleBarHeight():0) + (captionHeight()-buttonHeight())/2;
        const int vPadding = isTopEdge() ? 0 : s->smallSpacing()*customTitleBarHeight();
        const int hPadding = s->smallSpacing()*customButtonMargin();
        const auto buttons = m_leftButtons->buttons() + m_rightButtons->buttons();
        for( KDecoration3::DecorationButton* button : buttons )
        {
            button->setGeometry( QRectF( QPointF( 0, 0 ), QSizeF( bWidth, bHeight ) ) );
            static_cast<Button*>( button )->setFlag( Button::FlagNone );
            static_cast<Button*>( button )->setOffset( QPointF( 0, verticalOffset ) );
            static_cast<Button*>( button )->setIconSize( QSize( bWidth, bWidth ) );
        }

        // left buttons
        if( !m_leftButtons->buttons().isEmpty() )
        {

            // spacing
            m_leftButtons->setSpacing(s->smallSpacing()*customButtonSpacing());

            // padding
            if( isLeftEdge() )
            {
                // add offsets on the side buttons, to preserve padding, but satisfy Fitts's law
                auto button = static_cast<Button*>( m_leftButtons->buttons().front() );
                button->setGeometry( QRectF( QPointF( 0, 0 ), QSizeF( bWidth + hPadding, bHeight ) ) );
                button->setFlag( Button::FlagFirstInList );
                button->setHorizontalOffset( hPadding );

                m_leftButtons->setPos(QPointF(0, vPadding));

            } else m_leftButtons->setPos(QPointF(hPadding + borderLeft(), vPadding));

        }

        // right buttons
        if( !m_rightButtons->buttons().isEmpty() )
        {

            // spacing
            m_rightButtons->setSpacing(s->smallSpacing()*customButtonSpacing());

            // padding
            if( isRightEdge() )
            {

                auto button = static_cast<Button*>( m_rightButtons->buttons().back() );
                button->setGeometry( QRectF( QPointF( 0, 0 ), QSizeF( bWidth + hPadding, bHeight ) ) );
                button->setFlag( Button::FlagLastInList );

                m_rightButtons->setPos(QPointF(size().width() - m_rightButtons->geometry().width(), vPadding));

            } else m_rightButtons->setPos(QPointF(size().width() - m_rightButtons->geometry().width() - hPadding - borderRight(), vPadding));

        }

        update();

    }

    //________________________________________________________________
    void Decoration::paint(QPainter *painter, const QRectF &repaintRegion)
    {
        // TODO: optimize based on repaintRegion
        auto c = window();
        auto s = settings();
        
        // paint background
        if( !c->isShaded() )
        {
            painter->fillRect(rect(), Qt::transparent);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(Qt::NoPen);
            // ANCHOR
            if ( !borderColors() ){
                painter->setBrush( c->color( c->isActive() ? ColorGroup::Active : ColorGroup::Inactive, ColorRole::Frame ) );
            } else {
                painter->setBrush( this->titleBarColor() );
            }

            // clip away the top part
            if( !hideTitleBar() ) painter->setClipRect(QRectF(0, borderTop(), size().width(), size().height() - borderTop()), Qt::IntersectClip);

            painter->drawPath( windowShape() );
            painter->restore();
        }

        if( !hideTitleBar() ) paintTitleBar(painter, repaintRegion);

        if( hasBorders() && !s->isAlphaChannelSupported() )
        {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, false);
            painter->setBrush( Qt::NoBrush );
            painter->setPen( c->isActive() ?
                c->color( ColorGroup::Active, ColorRole::TitleBar ):
                c->color( ColorGroup::Inactive, ColorRole::Foreground ) );

            painter->drawRect( rect().adjusted( 0, 0, -1, -1 ).toRect() );
            painter->restore();
        }

        /*
        draw highlight box: only on the decoration's own borders, KWin draws the window contents over
        the rest. The hellotitlebarcolor effect draws it over the window contents all around, when it
        is loaded (see setWindowHighlightDrawnByEffect()).
        */
        if( drawHighlight() && !m_highlightDrawnByEffect ){
            const QColor titleBarColor = (  this->titleBarColor() );
            QColor sharpColor = titleBarColor.lighter(200);
            sharpColor.setAlpha(102);

            painter->save();
            painter->setRenderHint( QPainter::Antialiasing );
            painter->setPen( Qt::NoPen );

            // check if window has side borders or no borders at all and use a smooth gradient if no border to draw the highlight on is present
            if( hasNoSideBorders() || hasNoBorders() ){
                QLinearGradient gradient( 0, 0, 0, borderTop() );
                gradient.setColorAt(0.0, titleBarColor.lighter(200));
                gradient.setColorAt(0.25, titleBarColor);
                painter->setBrush( gradient );
            } else {
                painter->setBrush( sharpColor );
            }

            /*
            the highlight is the 1px wide ring between the window outline and the same outline
            moved inwards by 1px. Moving a rounded corner inwards by 1px takes 1px off its
            radius, so the inner corners are concentric with the outer ones: the line keeps its
            width all around and never reaches outside the window.
            */
            const qreal width = 1;
            QPainterPath ring = windowShape();
            ring.addPath( windowShape( width ) );
            ring.setFillRule( Qt::OddEvenFill );
            painter->drawPath( ring );

            painter->restore();
        }
    }

    //________________________________________________________________
    void Decoration::paintTitleBar(QPainter *painter, const QRectF &repaintRegion)
    {
        const auto c = window();
        const QRectF titleRect(QPointF(0, 0), QSizeF(size().width(), borderTop()));
        const QColor titleBarColor = (  this->titleBarColor() );
        auto l = m_internalSettings->drawTitleHighlight();

        if ( !titleRect.intersects(repaintRegion) ) return;

        painter->save();
        painter->setPen(Qt::NoPen);

        // render a linear gradient on titlebar including highlight area
        if( ( m_internalSettings->drawBackgroundGradient() && !invertGradient() ) 
            || ( !m_internalSettings->drawBackgroundGradient() && invertGradient() ) )
        {
            QColor color = ( this->titleBarColor() );
            int y = 0.2126*color.red()+0.7152*color.green()+0.0722*color.blue();
            const int lfv = y > 128? 104: 110;
            const int gv = y > 128? 95: 90;
            const int lightfactor = c->isActive()? lfv: 100;
            QLinearGradient gradient( 0, 0, 0, titleRect.height() );
            if(l){
                gradient.setColorAt(0.0, titleBarColor.lighter(185) );
                gradient.setColorAt(0.04, titleBarColor.lighter(lightfactor));
            } else {
                gradient.setColorAt(0.0, titleBarColor.lighter(lightfactor));
            }
            gradient.setColorAt(0.8, titleBarColor.lighter(gv));
            painter->setBrush(gradient);

        } else {
            // if user doesn't want a gradient, we only paint highlight line and titlebar color
            QLinearGradient gradient(0, 0, 0, titleRect.height());
            if(l){
                gradient.setColorAt(0.0, titleBarColor.lighter(185));
                gradient.setColorAt(0.04, titleBarColor);
            } else {
                gradient.setColorAt(0.0, titleBarColor);
            }
            painter->setBrush(gradient);

        }

        auto s = settings();

        // the top part of the window outline: same corners as the background and the highlight
        painter->setClipRect(titleRect, Qt::IntersectClip);
        painter->drawPath(windowShape());

        const QColor outlineColor( this->outlineColor() );
        if( !c->isShaded() && outlineColor.isValid() )
        {
            // titlebar separator line
            painter->setRenderHint( QPainter::Antialiasing, false );
            painter->setBrush( Qt::NoBrush );
            painter->setPen( outlineColor );
            painter->drawLine( QPointF( titleRect.left(), titleRect.bottom() - 1 ), QPointF( titleRect.right() - 1, titleRect.bottom() - 1 ) );
        }

        painter->restore();

        // draw caption
        if ( m_internalSettings->titleAlignment() != 4){
            painter->setFont(s->font());
            painter->setPen( fontColor() );
            const auto cR = captionRect();
            const QString caption = QFontMetricsF( s->font() ).elidedText(c->caption(), Qt::ElideMiddle, cR.first.width());
            painter->drawText(cR.first, cR.second | Qt::TextSingleLine, caption);
        }

        // draw all buttons
        m_leftButtons->paint(painter, repaintRegion);
        m_rightButtons->paint(painter, repaintRegion);

        // if (isHovered())
        // {
        //     Q_EMIT buttonHoveredChanged(b);
        // }

    }

    //________________________________________________________________
    int Decoration::customTitleBarHeight() const
    {
        const int titleBarHeight = m_internalSettings->titleBarHeightSpin();
        return titleBarHeight;
    }

    //________________________________________________________________
    int Decoration::customButtonMargin() const
    {
        const int buttonMargin = m_internalSettings->buttonMarginSpin();
        return buttonMargin;
    }

    //________________________________________________________________
    int Decoration::customButtonSpacing() const
    {
        const int buttonSpacing = m_internalSettings->buttonSpacingSpin();
        return buttonSpacing;
    }

    //________________________________________________________________
    int Decoration::customRadius() const
    {
        /*
        while the KDE-Rounded-Corners effect shapes the window, its corners are what shows: a
        smaller radius here would be cut to the effect's anyway, a larger one would leave a gap
        between the titlebar and the effect's outline. So always follow it then.
        */
        if( SettingsProvider::self()->cornersEffectShapes( this ) )
        { return SettingsProvider::self()->cornersEffectRadius( window()->isActive() ); }

        return m_internalSettings->borderRadiusSpin();
    }

    //________________________________________________________________
    QPainterPath Decoration::windowShape( qreal inset ) const
    {
        // an inset outline is concentric with the outer one: each corner loses the inset from its radius
        const QVector4D radii = windowCornerRadii();
        const auto inner = [inset]( float radius ) { return radius > 0 ? qMax( qreal( radius ) - inset, 0.0 ) : 0.0; };
        return roundedRectPath( rect().adjusted( inset, inset, -inset, -inset ),
            inner( radii.x() ), inner( radii.y() ), inner( radii.z() ), inner( radii.w() ) );
    }

    //________________________________________________________________
    QVector4D Decoration::windowCornerRadii() const
    {
        /*
        corners are round, except where they touch a screen edge the window is maximized or
        tiled against, or when there is no alpha channel to show round corners with
        */
        qreal radius = 0;
        if( settings()->isAlphaChannelSupported() && !isMaximized() ) radius = customRadius();

        const bool top = !isTopEdge();
        const bool bottom = !isBottomEdge();
        return QVector4D(
            ( top && !isLeftEdge() ) ? radius : 0,
            ( top && !isRightEdge() ) ? radius : 0,
            ( bottom && !isRightEdge() ) ? radius : 0,
            ( bottom && !isLeftEdge() ) ? radius : 0 );
    }

    //________________________________________________________________
    QColor Decoration::windowHighlightColor() const
    {
        // like the highlight line along the top of the titlebar: a lighter titlebar color, translucent
        if( !drawHighlight() || isMaximized() || window()->isShaded() ) return QColor();
        QColor color = titleBarColor().lighter( 200 );
        color.setAlpha( 102 );
        return color;
    }

    //________________________________________________________________
    void Decoration::setWindowHighlightDrawnByEffect( bool drawn )
    {
        if( m_highlightDrawnByEffect == drawn ) return;
        m_highlightDrawnByEffect = drawn;
        if( drawHighlight() ) update();
    }

    //________________________________________________________________
    int Decoration::buttonHeight() const
    {
        const int buttonSize = m_internalSettings->buttonSizeSpin();
        return buttonSize;
    }

    //________________________________________________________________
    int Decoration::captionHeight() const
    { return hideTitleBar() ? borderTop() : borderTop() - settings()->smallSpacing()*(customTitleBarHeight() + customTitleBarHeight() ) - 1; }

    //________________________________________________________________
    QPair<QRectF,Qt::Alignment> Decoration::captionRect() const
    {
        if( hideTitleBar() ) return qMakePair( QRectF(), Qt::Alignment( Qt::AlignCenter ) );
        else {

            auto c = window();
            const int leftOffset = m_leftButtons->buttons().isEmpty() ?
                customButtonMargin()*settings()->smallSpacing():
                m_leftButtons->geometry().x() + m_leftButtons->geometry().width() + customButtonMargin()*settings()->smallSpacing();

            const int rightOffset = m_rightButtons->buttons().isEmpty() ?
                customButtonMargin()*settings()->smallSpacing() :
                size().width() - m_rightButtons->geometry().x() + customButtonMargin()*settings()->smallSpacing();

         
            const int yOffset = settings()->smallSpacing()*customTitleBarHeight();
            const QRectF maxRect( leftOffset, yOffset, size().width() - leftOffset - rightOffset, captionHeight() );

            switch( m_internalSettings->titleAlignment() )
            {
                case InternalSettings::AlignLeft:
                return qMakePair( maxRect, Qt::Alignment( Qt::AlignVCenter|Qt::AlignLeft ) );

                case InternalSettings::AlignRight:
                return qMakePair( maxRect, Qt::Alignment( Qt::AlignVCenter|Qt::AlignRight ) );

                case InternalSettings::AlignCenter:
                return qMakePair( maxRect, Qt::Alignment( Qt::AlignCenter ) );

                default:
                case InternalSettings::AlignCenterFullWidth:
                {

                    // full caption rect
                    const QRectF fullRect( 0, yOffset, size().width(), captionHeight() );
                    QRectF boundingRect( settings()->fontMetrics().boundingRect( c->caption() ) );

                    // text bounding rect
                    boundingRect.setTop( yOffset );
                    boundingRect.setHeight( captionHeight() );
                    boundingRect.moveLeft( ( size().width() - boundingRect.width() )/2 );

                    if( boundingRect.left() < leftOffset ) return qMakePair( maxRect, Qt::Alignment( Qt::AlignVCenter|Qt::AlignLeft ) );
                    else if( boundingRect.right() > size().width() - rightOffset ) return qMakePair( maxRect, Qt::Alignment( Qt::AlignVCenter|Qt::AlignRight ) );
                    else return qMakePair( fullRect, Qt::Alignment( Qt::AlignCenter ) );

                }

            }

        }

    }

    //________________________________________________________________
    void Decoration::createShadow()
    {
        auto c = window();

        const int shadowSizeEnum = m_internalSettings->shadowSize();
        const QColor shadowColor = m_internalSettings->shadowColor();
        const int radius = customRadius();

        const CompositeShadowParams params = lookupShadowParams( shadowSizeEnum );
        if( params.isNone() )
        {
            setShadow( std::shared_ptr<KDecoration3::DecorationShadow>() );
            return;
        }

        // shadow strength, reduced for inactive windows
        qreal strength = static_cast<qreal>( m_internalSettings->shadowStrength() ) / 255.0;
        if( !c->isActive() )
        {
            switch( m_internalSettings->inactiveShadowBehaviour() )
            {
                default:
                case InternalSettings::RegularShadows: strength /= 2; break;
                case InternalSettings::LightShadows: strength /= 4; break;
                case InternalSettings::NoShadows: strength = 0; break;
            }
        }

        // the outline drawn around the window depends on how bright the window is
        const QColor windowColor = c->palette().color( QPalette::Window );
        const int y = 0.2126*windowColor.red() + 0.7152*windowColor.green() + 0.0722*windowColor.blue();
        const bool dark = y < 180;

        /*
        the KDE-Rounded-Corners effect repaints the window corners, the shadow right around them
        included: an outline drawn here would be cut off at every corner. When it shapes this
        window, leave the outline to the effect (its "outer outline" follows its own corners).
        */
        const bool drawOutline = !SettingsProvider::self()->cornersEffectShapes( this );

        const QString key = QStringLiteral( "%1|%2|%3|%4|%5|%6|%7" )
            .arg( shadowSizeEnum )
            .arg( shadowColor.rgba() )
            .arg( radius )
            .arg( qRound( strength*1000 ) )
            .arg( dark )
            .arg( c->isShaded() ? qRound( borderTop() ) : -1 )
            .arg( drawOutline );

        auto& shadow = g_shadowCache[key];
        if( !shadow )
        {

            auto withOpacity = [](const QColor &color, qreal opacity) -> QColor {
                QColor c(color);
                c.setAlphaF(opacity);
                return c;
            };

            const QSize boxSize = BoxShadowRenderer::calculateMinimumBoxSize(params.shadow1.radius)
                .expandedTo(BoxShadowRenderer::calculateMinimumBoxSize(params.shadow2.radius));

            BoxShadowRenderer shadowRenderer;
            shadowRenderer.setBorderRadius(radius + 0.5);
            shadowRenderer.setBoxSize(boxSize);
            shadowRenderer.setDevicePixelRatio(1.0); // TODO: Create HiDPI shadows?

            shadowRenderer.addShadow(params.shadow1.offset, params.shadow1.radius,
                withOpacity(shadowColor, params.shadow1.opacity * strength));
            shadowRenderer.addShadow(params.shadow2.offset, params.shadow2.radius,
                withOpacity(shadowColor, params.shadow2.opacity * strength));

            QImage shadowTexture = shadowRenderer.render();

            QPainter painter(&shadowTexture);
            painter.setRenderHint(QPainter::Antialiasing);

            const QRect outerRect = shadowTexture.rect();

            QRect boxRect(QPoint(0, 0), boxSize);
            boxRect.moveCenter(outerRect.center());

            // Mask out inner rect.
            const QMargins padding = QMargins(
                boxRect.left() - outerRect.left() - Metrics::Shadow_Overlap - params.offset.x(),
                boxRect.top() - outerRect.top() - Metrics::Shadow_Overlap - params.offset.y(),
                outerRect.right() - boxRect.right() - Metrics::Shadow_Overlap + params.offset.x(),
                outerRect.bottom() - boxRect.bottom() - Metrics::Shadow_Overlap + params.offset.y());
            const QRect innerRect = outerRect - padding;

            const QRect titleRect(
                QPoint(
                    boxRect.left() - outerRect.left() - Metrics::Shadow_Overlap - params.offset.x(),
                    boxRect.top() - outerRect.top() - Metrics::Shadow_Overlap - params.offset.y()
                ),
                QSize(boxRect.width() + (outerRect.left() + Metrics::Shadow_Overlap + params.offset.x())*2, qRound( borderTop() )));

            // the window, in shadow texture coordinates
            const QRectF windowRect( c->isShaded() ? titleRect : innerRect );
            const QPainterPath windowPath = roundedRectPath( windowRect, radius, radius, radius, radius );

            /*
            Mask out the window, 1px short of its edge. The texture is drawn at scale 1 and KWin
            scales it with linear filtering: at a fractional display scale the screen pixel right
            outside the window blends the shadow with the cut-out texel next to it, by an amount that
            changes with the window position, which looks like a gap between window and shadow that
            flickers while the window moves. With the cut-out edge 1px inside the window, that blend
            happens under the window and the pixels outside get the full shadow. The inset ring stays
            concentric with the window corners (radius - 1).
            */
            const qreal maskInset = 1;
            const qreal maskRadius = std::max<qreal>( radius - maskInset, 0 );
            const QPainterPath maskPath = roundedRectPath(
                windowRect.adjusted( maskInset, maskInset, -maskInset, -maskInset ),
                maskRadius, maskRadius, maskRadius, maskRadius );

            /*
            Cut out, for dark color schemes too: KWin draws the shadow texture under the edges of
            the window as well, and anything left there shows through a translucent window (black
            bars along the edges of a translucent Konsole, with the black that used to be drawn
            here for dark color schemes).
            */
            painter.setPen(Qt::NoPen);
            painter.setBrush(Qt::black);
            painter.setCompositionMode(QPainter::CompositionMode_DestinationOut);
            painter.drawPath( maskPath );

            /*
            Draw outline: the 1px wide ring right outside the window, between the window outline
            and the same outline moved outwards by 1px. Moving a rounded corner outwards by 1px adds
            1px to its radius, so the ring is concentric with the window corners and hugs them,
            instead of a line centred on the window edge that sticks out at the corners.
            */
            if( drawOutline )
            {
                const qreal outlineWidth = 1;
                QPainterPath outline = roundedRectPath(
                    windowRect.adjusted( -outlineWidth, -outlineWidth, outlineWidth, outlineWidth ),
                    radius + outlineWidth, radius + outlineWidth, radius + outlineWidth, radius + outlineWidth );
                outline.addPath( windowPath );
                outline.setFillRule( Qt::OddEvenFill );

                if( dark ){
                    painter.setBrush(shadowColor);
                    painter.setCompositionMode(QPainter::CompositionMode_Darken);
                } else {
                    painter.setBrush(withOpacity(shadowColor, 0.6 * strength));
                    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
                }
                painter.drawPath( outline );
            }

            painter.end();

            shadow = std::make_shared<KDecoration3::DecorationShadow>();
            shadow->setPadding(padding);
            shadow->setInnerShadowRect(QRect(outerRect.center(), QSize(1, 1)));
            shadow->setShadow(shadowTexture);
        }

        setShadow(shadow);
    }

} // namespace


#include "hellodecoration.moc"
