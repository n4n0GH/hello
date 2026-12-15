#ifndef HELLO_DECORATION_H
#define HELLO_DECORATION_H

/*
 * Copyright 2014  Martin Gräßlin <mgraesslin@kde.org>
 * Copyright 2014  Hugo Pereira Da Costa <hugo.pereira@free.fr>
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

#include "hello.h"
#include "hellosettings.h"

#include <KDecoration3/Decoration>
#include <KDecoration3/DecoratedWindow>
#include <KDecoration3/DecorationSettings>

#include <QPainterPath>
#include <QPalette>
#include <QPropertyAnimation>
#include <QVariantAnimation>
#include <QVariant>
#include <QVector4D>

#include <memory>

namespace KDecoration3
{
    class DecorationButton;
    class DecorationButtonGroup;
}

namespace Hello
{
    class Button;
    class Decoration : public KDecoration3::Decoration
    {
        Q_OBJECT

        //* declare active state opacity
        Q_PROPERTY( qreal opacity READ opacity WRITE setOpacity )

        public:

        //* constructor
        explicit Decoration(QObject *parent = nullptr, const QVariantList &args = QVariantList());

        //* destructor
        virtual ~Decoration();

        //* paint
        void paint(QPainter *painter, const QRectF &repaintRegion) override;

        //* internal settings
        InternalSettingsPtr internalSettings() const
        { return m_internalSettings; }

        //* caption height
        int captionHeight() const;

        //* button height
        int buttonHeight() const;

        // button spacing
        int customButtonSpacing() const;

        // button margin
        int customButtonMargin() const;

        // border radius: follows the KDE-Rounded-Corners effect when asked to, else the configured value
        int customRadius() const;

        // title bar height
        int customTitleBarHeight() const;

        //* outline of the whole window, with the corners rounded where they should be.
        //* With an inset, the same outline moved inwards, with concentric corners
        QPainterPath windowShape( qreal inset = 0 ) const;

        //*@name active state change animation
        //@{
        void setOpacity( qreal );

        qreal opacity() const
        { return m_opacity; }

        //@}

        //*@name colors
        //@{
        QColor titleBarColor() const;
        QColor outlineColor() const;
        QColor fontColor() const;
        QColor customTitleBarColor() const;
        //@}

        //*@name titlebar color taken from the window contents
        //* the hellotitlebarcolor KWin effect samples the window and calls these,
        //* through the meta object system: keep the names in sync with kwin-effect/
        //@{
        Q_INVOKABLE bool wantsSampledTitleBarColor() const;

        //* an invalid color drops the sample: the titlebar goes back to its usual color
        Q_INVOKABLE void setSampledTitleBarColor( const QColor &color );

        //* like setSampledTitleBarColor(), but fades from the current titlebar color: for a
        //* window that is shown already
        Q_INVOKABLE void fadeToSampledTitleBarColor( const QColor &color );

        //* the color scheme's window background (toolbars) and view background (sidebars, lists),
        //* to recognize a toolbar next to a sidebar that reaches up to the titlebar
        Q_INVOKABLE QColor schemeWindowColor() const;
        Q_INVOKABLE QColor schemeViewColor() const;
        //@}

        //*@name highlight line around the window
        //* drawn by the hellotitlebarcolor KWin effect over the window contents, which a decoration
        //* cannot paint over: keep the names in sync with kwin-effect/
        //@{

        //* the color of the line, invalid when there is none
        Q_INVOKABLE QColor windowHighlightColor() const;

        //* the radii of the window corners: top left, top right, bottom right, bottom left
        Q_INVOKABLE QVector4D windowCornerRadii() const;

        //* whether the effect draws the line: the decoration then leaves it out
        Q_INVOKABLE void setWindowHighlightDrawnByEffect( bool drawn );
        //@}

        //*@name maximization modes
        //@{
        inline bool isMaximized() const;
        inline bool isMaximizedHorizontally() const;
        inline bool isMaximizedVertically() const;

        inline bool isLeftEdge() const;
        inline bool isRightEdge() const;
        inline bool isTopEdge() const;
        inline bool isBottomEdge() const;

        inline bool hideTitleBar() const;
        inline bool matchTitleBarColor( void ) const;
        inline bool customColorBoxEx() const;
        inline bool forceBrightFonts() const;
        inline bool invertGradient() const;
        inline bool invertSeparator() const;
        inline bool drawHighlight() const;
        inline bool borderColors() const;
        //@}
        
        //* check for button hover to aid unison hovering
        //  taken from trmdi's patch for SierraBreezeEnhanced
        //  https://github.com/kupiqu/SierraBreezeEnhanced/commit/a920c8585fe18c3fc10866eee72171a0a3894ff2
        //@{
        bool m_buttonHovered = false;
        bool buttonHovered() const
        { return m_buttonHovered; }

        Q_SIGNALS:
        void buttonHoveredChanged  ();

        //* asks the hellotitlebarcolor KWin effect to sample the window contents again
        void sampledTitleBarColorRequested();

        public Q_SLOTS:
        void setButtonHovered ( bool value);

        protected:
        void hoverMoveEvent (QHoverEvent *event) override;
        void hoverLeaveEvent (QHoverEvent *event) override;
        //@}

        public Q_SLOTS:
        bool init() override;

        private Q_SLOTS:
        void reconfigure();
        void recalculateBorders();
        void updateButtonsGeometry();
        void updateButtonsGeometryDelayed();
        void updateTitleBar();
        void updateAnimationState();

        private:

        //* return the rect in which caption will be drawn
        QPair<QRectF,Qt::Alignment> captionRect() const;

        void createButtons();
        void paintTitleBar(QPainter *painter, const QRectF &repaintRegion);
        void createShadow();

        //* whether the titlebar is painted with the color sampled from the window contents
        bool useSampledTitleBarColor() const;

        //* the titlebar color without a sample: the custom color or the automatic one
        QColor unsampledTitleBarColor() const;

        //* the titlebar color of the window's color scheme, fading between active and inactive
        QColor schemeTitleBarColor() const;

        /*
        whether the window has titlebar colors of its own: an app can hand KWin a color scheme
        for its window (KDE apps do for their color scheme menu, Kite for private windows), and
        then the titlebar takes that scheme's colors, not a sampled or a custom one
        */
        void updateOwnTitleBarColors();

        //*@name border size
        //@{
        int borderSize(bool bottom = false) const;
        inline bool hasBorders() const;
        inline bool hasNoBorders() const;
        inline bool hasNoSideBorders() const;
        //@}

        InternalSettingsPtr m_internalSettings;
        KDecoration3::DecorationButtonGroup *m_leftButtons = nullptr;
        KDecoration3::DecorationButtonGroup *m_rightButtons = nullptr;

        //* active state change animation
        QPropertyAnimation *m_animation;

        //* active state change opacity
        qreal m_opacity = 0;

        //* color of the window contents below the titlebar, invalid until sampled
        QColor m_sampledTitleBarColor;

        //* see updateOwnTitleBarColors()
        bool m_hasOwnTitleBarColors = false;

        //* see setWindowHighlightDrawnByEffect()
        bool m_highlightDrawnByEffect = false;

        /*
        what the last sample was taken with: a sample is only requested again when these change, not
        for every palette notification or settings reload (a popover that dims the window then would
        darken the titlebar)
        */
        QPalette m_sampledPalette;
        QMarginsF m_sampledBorders;
        bool m_wantedSample = false;

        //* fade to a new sampled color: from this color, over the animation's progress (0 to 1)
        QColor m_sampledFadeFrom;
        QVariantAnimation *m_sampledFade;

    };

    bool Decoration::hasBorders() const
    {
        if( m_internalSettings && m_internalSettings->mask() & BorderSize ) return m_internalSettings->borderSize() > InternalSettings::BorderNoSides;
        else return settings()->borderSize() > KDecoration3::BorderSize::NoSides;
    }

    bool Decoration::hasNoBorders() const
    {
        if( m_internalSettings && m_internalSettings->mask() & BorderSize ) return m_internalSettings->borderSize() == InternalSettings::BorderNone;
        else return settings()->borderSize() == KDecoration3::BorderSize::None;
    }

    bool Decoration::hasNoSideBorders() const
    {
        if( m_internalSettings && m_internalSettings->mask() & BorderSize ) return m_internalSettings->borderSize() == InternalSettings::BorderNoSides;
        else return settings()->borderSize() == KDecoration3::BorderSize::NoSides;
    }

    bool Decoration::isMaximized() const
    { return window()->isMaximized() && !m_internalSettings->drawBorderOnMaximizedWindows(); }

    bool Decoration::isMaximizedHorizontally() const
    { return window()->isMaximizedHorizontally() && !m_internalSettings->drawBorderOnMaximizedWindows(); }

    bool Decoration::isMaximizedVertically() const
    { return window()->isMaximizedVertically() && !m_internalSettings->drawBorderOnMaximizedWindows(); }

    bool Decoration::isLeftEdge() const
    { return (window()->isMaximizedHorizontally() || window()->adjacentScreenEdges().testFlag( Qt::LeftEdge ) ) && !m_internalSettings->drawBorderOnMaximizedWindows(); }

    bool Decoration::isRightEdge() const
    { return (window()->isMaximizedHorizontally() || window()->adjacentScreenEdges().testFlag( Qt::RightEdge ) ) && !m_internalSettings->drawBorderOnMaximizedWindows(); }

    bool Decoration::isTopEdge() const
    { return (window()->isMaximizedVertically() || window()->adjacentScreenEdges().testFlag( Qt::TopEdge ) ) && !m_internalSettings->drawBorderOnMaximizedWindows(); }

    bool Decoration::isBottomEdge() const
    { return (window()->isMaximizedVertically() || window()->adjacentScreenEdges().testFlag( Qt::BottomEdge ) ) && !m_internalSettings->drawBorderOnMaximizedWindows(); }

    bool Decoration::hideTitleBar() const
    { return m_internalSettings->hideTitleBar() && !window()->isShaded(); }

    bool Decoration::matchTitleBarColor() const
    { return m_internalSettings->matchTitleBarColor(); }
    
    bool Decoration::customColorBoxEx() const
    { return m_internalSettings->customColorBoxEx(); }

    bool Decoration::forceBrightFonts() const
    { return m_internalSettings->forceBrightFonts(); }

    bool Decoration::invertGradient() const
    { return m_internalSettings->invertGradient(); }

    bool Decoration::invertSeparator() const
    { return m_internalSettings->invertSeparator(); }

    bool Decoration::drawHighlight() const
    { return m_internalSettings->drawHighlight(); }

    bool Decoration::borderColors() const
    { return m_internalSettings->borderColors(); }

}

#endif
