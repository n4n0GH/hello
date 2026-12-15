/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <effect/effect.h>

#include <QColor>
#include <QElapsedTimer>
#include <QHash>

#include <memory>

class QTimer;

namespace KWin
{
    class EffectWindow;
    class GLShader;
}

namespace Hello
{

    /*
    Samples the window contents a few pixels below the titlebar and hands the color to
    the hello decoration, which may use it as titlebar color.

    The decoration and the effect only talk through Qt's meta object system, so neither
    links against the other:
      - Hello::Decoration::wantsSampledTitleBarColor() -> bool
      - Hello::Decoration::setSampledTitleBarColor(QColor), fadeToSampledTitleBarColor(QColor)
      - Hello::Decoration::schemeWindowColor() -> QColor
      - Hello::Decoration::schemeViewColor() -> QColor
      - Hello::Decoration::sampledTitleBarColorRequested() signal, to sample again

    Sampling renders a thin strip along the top of the window contents into a small offscreen
    texture and reads it back: the color 20px from the left, unless that is a sidebar next
    to a toolbar or the highlight line of a tab bar, and nothing when the strip is content rather than a flat band of one or two
    colors (see readColor()). It happens when the window is added, before its first frame is painted,
    and once more when the window has settled (or after the decoration asked for it),
    never while painting the screen.

    It also draws the decoration's highlight line around the window, over the window contents, which a
    decoration cannot paint over: a 1px ring along the window edge, right after KWin has drawn the
    window (see drawWindow()).
    */
    class TitleBarColorEffect : public KWin::Effect
    {
        Q_OBJECT

        public:
        TitleBarColorEffect();
        ~TitleBarColorEffect() override;

        static bool supported();

        bool drawWindow( const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, KWin::EffectWindow *window,
            int mask, const KWin::Region &deviceRegion, KWin::WindowPaintData &data ) override;

        private Q_SLOTS:
        void slotWindowAdded( KWin::EffectWindow *window );
        void slotWindowDecorationChanged( KWin::EffectWindow *window );
        void slotWindowDamaged( KWin::EffectWindow *window );
        void slotWindowGone( KWin::EffectWindow *window );
        void slotDecorationRequestedSample();
        void slotDecorationDamaged();
        void slotWindowFinishUserMovedResized( KWin::EffectWindow *window );

        private:

        //* connect to the decoration of the window, and sample it if it wants that
        void track( KWin::EffectWindow *window );

        //* sample once the window contents have settled
        void scheduleSample( KWin::EffectWindow *window );
        void sample( KWin::EffectWindow *window );

        //* hand the color to the decoration: at once, or fading to it for a window that is shown already
        enum class Delivery { Immediate, Fade };
        void deliver( KWin::EffectWindow *window, const QColor &color, Delivery delivery );
        void cancel( KWin::EffectWindow *window );

        //* what readColor() finds below the titlebar
        struct Reading
        {
            enum class Kind
            {
                //* the window has not drawn anything there yet
                Nothing,
                //* content (a map, a picture, a video) rather than a toolbar or a header: no color to take
                Content,
                //* a color for the titlebar
                Color,
            };

            Kind kind = Kind::Nothing;
            QColor color;
        };

        //* read the window contents below the titlebar
        Reading readColor( KWin::EffectWindow *window ) const;

        struct Pending
        {
            QTimer *timer = nullptr;
            QElapsedTimer age;
            int attempts = 0;
        };

        QHash<KWin::EffectWindow*, Pending> m_pending;

        //* draw the highlight line of the decoration over the window contents
        void drawHighlight( const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, KWin::EffectWindow *window,
            const KWin::Region &deviceRegion, const KWin::WindowPaintData &data );

        //* whether the line is left out for now, while wobbly windows bend the window
        bool isBent( KWin::EffectWindow *window ) const;

        //* tell the decoration of a window whether the effect draws its highlight line
        void handOverHighlight( KWin::EffectWindow *window, bool drawn ) const;

        //* the highlight color each window was last drawn with, to repaint it all when it changes
        QHash<KWin::EffectWindow*, QColor> m_highlightColors;

        //* when a window last stopped being moved: wobbly windows keep bending it a little longer
        QHash<KWin::EffectWindow*, QElapsedTimer> m_lastMoved;

        std::unique_ptr<KWin::GLShader> m_highlightShader;
        bool m_highlightShaderFailed = false;

    };

}
