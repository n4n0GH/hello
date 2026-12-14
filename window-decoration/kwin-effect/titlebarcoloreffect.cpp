/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The offscreen rendering follows ScreenShotManager::takeScreenShot() of KWin's
 * screenshot plugin (src/plugins/screenshot/screenshot.cpp), restricted to one pixel.
 */

#include "titlebarcoloreffect.h"

#include <compositor.h>
#include <core/renderdevice.h>
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <main.h>
#include <opengl/eglcontext.h>
#include <opengl/glframebuffer.h>
#include <opengl/gltexture.h>
#include <scene/decorationitem.h>
#include <scene/itemrenderer.h>
#include <scene/shadowitem.h>
#include <scene/windowitem.h>
#include <scene/workspacescene.h>
#include <window.h>

#include <KDecoration3/Decoration>

#include <QImage>
#include <QTimer>
#include <QtMath>

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace
{
    // where to sample, in logical pixels: from the left edge of the window frame,
    // and from the top of the window contents (right below the titlebar)
    constexpr qreal s_sampleX = 20;
    constexpr qreal s_sampleY = 2;

    // after the first sample, sample again once the window has not been repainted for this long...
    constexpr int s_settleDelay = 150;
    // ...but not longer than this after it was mapped, for windows that never stop repainting
    constexpr int s_maxWait = 1500;
    // when there is nothing to sample yet, try again a few times
    constexpr int s_retryDelay = 250;
    constexpr int s_maxAttempts = 5;

    // below this (premultiplied) alpha the window has not drawn anything there
    constexpr int s_minAlpha = 16;

    /*
    A sidebar in the color scheme's view background can reach up to the titlebar while the rest
    of the window has a toolbar: when the sample is the view background, look further right, at
    these fractions of the window width, for the color scheme's window background (the color of
    toolbars).
    */
    constexpr qreal s_toolbarSamples[] = { 0.3, 0.5, 0.7, 0.9 };
    // how far a channel may be off and still match a color scheme color
    constexpr int s_matchTolerance = 2;

    /*
    A tab bar right below the titlebar can have a highlight line in the highlight color along the
    top of its current tab. When the sample is colorful, look a little further down, below the
    line, at these many spots this far apart: when they all show the color scheme's window
    background, that is the tab bar's color, and the titlebar takes it.
    */
    constexpr int s_tabSamples = 2;
    constexpr int s_tabSampleSpacing = 3;
    // how far apart the strongest and weakest channels of a colorful color are, at least
    constexpr int s_colorfulChroma = 40;

    /*
    Toolbars and headers are flat: the strip below the titlebar is one color, or two next to a
    sidebar, plus a separator line here and there. Content that reaches up to the titlebar (a map,
    a picture, a video) has many colors, and anti-aliased edges between them. The strip counts as
    a flat band when its most common colors cover nearly all of it.
    */
    constexpr int s_bandColors = 2;
    constexpr qreal s_bandCoverage = 0.97;
    // distinct colors to tell apart before the rest counts as content anyway
    constexpr int s_maxDistinctColors = 32;

    bool sameColor( const QColor &a, const QColor &b )
    {
        return std::abs( a.red() - b.red() ) <= s_matchTolerance
            && std::abs( a.green() - b.green() ) <= s_matchTolerance
            && std::abs( a.blue() - b.blue() ) <= s_matchTolerance;
    }

    // the color of a premultiplied RGBA pixel, invalid where the window has not drawn anything
    QColor pixelColor( const uchar *pixel )
    {
        const int a = pixel[3];
        if( a < s_minAlpha ) return QColor();

        // the titlebar itself is opaque, so a translucent window just gives its color: undo the premultiplied alpha
        const auto unpremultiply = [a]( int value ) { return std::clamp( value*255/a, 0, 255 ); };
        return QColor( unpremultiply( pixel[0] ), unpremultiply( pixel[1] ), unpremultiply( pixel[2] ) );
    }

    // a color rather than a gray
    bool isColorful( const QColor &color )
    {
        const int strongest = std::max( { color.red(), color.green(), color.blue() } );
        const int weakest = std::min( { color.red(), color.green(), color.blue() } );
        return strongest - weakest >= s_colorfulChroma;
    }

    // whether a row of the strip is a flat band, and `color` one of its main colors (see s_bandColors)
    bool isFlatBand( const QImage &strip, int row, const QColor &color )
    {
        struct Bin { QColor color; int count; };
        std::vector<Bin> bins;
        bins.reserve( s_maxDistinctColors );

        int drawn = 0;
        const uchar *line = strip.constScanLine( row );
        for( int column = 0; column < strip.width(); ++column )
        {
            const QColor pixel = pixelColor( line + 4*column );
            if( !pixel.isValid() ) continue;
            ++drawn;

            const auto bin = std::find_if( bins.begin(), bins.end(), [&pixel]( const Bin &bin ) { return sameColor( bin.color, pixel ); } );
            if( bin != bins.end() ) ++bin->count;
            else if( int( bins.size() ) < s_maxDistinctColors ) bins.push_back( { pixel, 1 } );
        }

        if( drawn == 0 ) return false;

        // the most common colors first
        std::sort( bins.begin(), bins.end(), []( const Bin &a, const Bin &b ) { return a.count > b.count; } );
        const int main = std::min<int>( bins.size(), s_bandColors );

        int covered = 0;
        bool hasColor = false;
        for( int i = 0; i < main; ++i )
        {
            covered += bins[i].count;
            hasColor |= sameColor( bins[i].color, color );
        }

        return hasColor && covered >= s_bandCoverage*drawn;
    }

    // a color the decoration takes from the window's color scheme: invalid if it does not know it
    QColor schemeColor( KDecoration3::Decoration *decoration, const char *method )
    {
        QColor color;
        QMetaObject::invokeMethod( decoration, method, Qt::DirectConnection, Q_RETURN_ARG( QColor, color ) );
        return color;
    }

    bool isHelloDecoration( const KDecoration3::Decoration *decoration )
    { return decoration && decoration->inherits( "Hello::Decoration" ); }

    bool wantsSample( KDecoration3::Decoration *decoration )
    {
        if( !isHelloDecoration( decoration ) ) return false;
        bool wants = false;
        QMetaObject::invokeMethod( decoration, "wantsSampledTitleBarColor", Qt::DirectConnection, Q_RETURN_ARG( bool, wants ) );
        return wants;
    }
}

namespace Hello
{

    //________________________________________________________________
    TitleBarColorEffect::TitleBarColorEffect()
    {
        connect( KWin::effects, &KWin::EffectsHandler::windowAdded, this, &TitleBarColorEffect::slotWindowAdded );
        connect( KWin::effects, &KWin::EffectsHandler::windowClosed, this, &TitleBarColorEffect::slotWindowGone );
        connect( KWin::effects, &KWin::EffectsHandler::windowDeleted, this, &TitleBarColorEffect::slotWindowGone );

        // the effect may be loaded while windows are open already
        const auto windows = KWin::effects->stackingOrder();
        for( KWin::EffectWindow *window : windows )
        {
            if( !window->isDeleted() ) slotWindowAdded( window );
        }
    }

    //________________________________________________________________
    TitleBarColorEffect::~TitleBarColorEffect() = default;

    //________________________________________________________________
    bool TitleBarColorEffect::supported()
    { return KWin::effects->isOpenGLCompositing(); }

    //________________________________________________________________
    void TitleBarColorEffect::slotWindowAdded( KWin::EffectWindow *window )
    {
        connect( window, &KWin::EffectWindow::windowDecorationChanged, this, &TitleBarColorEffect::slotWindowDecorationChanged, Qt::UniqueConnection );
        track( window );
    }

    //________________________________________________________________
    void TitleBarColorEffect::slotWindowDecorationChanged( KWin::EffectWindow *window )
    {
        cancel( window );
        track( window );
    }

    //________________________________________________________________
    void TitleBarColorEffect::track( KWin::EffectWindow *window )
    {
        KDecoration3::Decoration *decoration = window->decoration();
        if( !isHelloDecoration( decoration ) ) return;

        // the decoration asks for a new sample when its settings or the color scheme change
        connect( decoration, SIGNAL(sampledTitleBarColorRequested()), this, SLOT(slotDecorationRequestedSample()), Qt::UniqueConnection );

        if( !wantsSample( decoration ) ) return;

        /*
        sample right away: a window is added once its first frame has been committed, but
        before KWin has painted it, so the titlebar has its color from the very first frame.
        Apps often finish drawing a bit later though, so sample again once the window settles.
        */
        const Reading reading = readColor( window );

        /*
        Some apps show pure black where they have not drawn yet in their first frame (System
        Settings does, right below the titlebar): do not flash a black titlebar for that. A window
        that is black there gets its color from the next sample, moments later.
        */
        if( reading.kind == Reading::Kind::Color && reading.color != QColor( Qt::black ) ) deliver( window, reading.color, Delivery::Immediate );
        else if( reading.kind == Reading::Kind::Content ) deliver( window, QColor(), Delivery::Immediate );
        scheduleSample( window );
    }

    //________________________________________________________________
    void TitleBarColorEffect::deliver( KWin::EffectWindow *window, const QColor &color, Delivery delivery )
    {
        KDecoration3::Decoration *decoration = window->decoration();
        if( !isHelloDecoration( decoration ) ) return;

        // a decoration from before the fade does not have fadeToSampledTitleBarColor(): set the color then
        if( delivery == Delivery::Fade
            && QMetaObject::invokeMethod( decoration, "fadeToSampledTitleBarColor", Qt::DirectConnection, Q_ARG( QColor, color ) ) )
        { return; }

        QMetaObject::invokeMethod( decoration, "setSampledTitleBarColor", Qt::DirectConnection, Q_ARG( QColor, color ) );
    }

    //________________________________________________________________
    void TitleBarColorEffect::slotDecorationRequestedSample()
    {
        const QObject *decoration = sender();
        const auto windows = KWin::effects->stackingOrder();
        for( KWin::EffectWindow *window : windows )
        {
            if( window->decoration() != decoration ) continue;
            if( !window->isDeleted() && wantsSample( window->decoration() ) ) scheduleSample( window );
            return;
        }
    }

    //________________________________________________________________
    void TitleBarColorEffect::scheduleSample( KWin::EffectWindow *window )
    {
        auto it = m_pending.find( window );
        if( it == m_pending.end() )
        {
            Pending pending;
            pending.timer = new QTimer( this );
            pending.timer->setSingleShot( true );
            connect( pending.timer, &QTimer::timeout, this, [this, window]() { sample( window ); } );
            it = m_pending.insert( window, pending );

            // every repaint of the window postpones sampling a little, until it settles
            connect( window, &KWin::EffectWindow::windowDamaged, this, &TitleBarColorEffect::slotWindowDamaged, Qt::UniqueConnection );
        }

        it->age.start();
        it->attempts = 0;
        it->timer->start( s_settleDelay );
    }

    //________________________________________________________________
    void TitleBarColorEffect::slotWindowDamaged( KWin::EffectWindow *window )
    {
        auto it = m_pending.find( window );
        if( it == m_pending.end() ) return;

        // still waiting for the first sample: give the window time to finish drawing
        if( it->attempts == 0 && it->age.elapsed() < s_maxWait ) it->timer->start( s_settleDelay );
    }

    //________________________________________________________________
    void TitleBarColorEffect::sample( KWin::EffectWindow *window )
    {
        auto it = m_pending.find( window );
        if( it == m_pending.end() ) return;

        KDecoration3::Decoration *decoration = window->decoration();
        if( window->isDeleted() || !wantsSample( decoration ) )
        {
            cancel( window );
            return;
        }

        const Reading reading = readColor( window );
        if( reading.kind == Reading::Kind::Nothing )
        {
            // nothing drawn there yet
            if( ++it->attempts < s_maxAttempts ) it->timer->start( s_retryDelay );
            else cancel( window );
            return;
        }

        /*
        the window is shown by now: fade the titlebar to its new color, or back to its usual
        color for content (a map that finished loading after a flat placeholder, say)
        */
        cancel( window );
        deliver( window, reading.kind == Reading::Kind::Color ? reading.color : QColor(), Delivery::Fade );
    }

    //________________________________________________________________
    void TitleBarColorEffect::cancel( KWin::EffectWindow *window )
    {
        auto it = m_pending.find( window );
        if( it == m_pending.end() ) return;

        it->timer->stop();
        it->timer->deleteLater();
        m_pending.erase( it );
        disconnect( window, &KWin::EffectWindow::windowDamaged, this, &TitleBarColorEffect::slotWindowDamaged );
    }

    //________________________________________________________________
    void TitleBarColorEffect::slotWindowGone( KWin::EffectWindow *window )
    { cancel( window ); }

    //________________________________________________________________
    /*
    Renders `geometry` (global logical coordinates) of the window contents, without decoration and
    shadow, at `scale` into an image of `size` pixels, premultiplied RGBA. Null when it cannot.
    */
    static QImage renderContents( KWin::EffectWindow *effectWindow, const KWin::RectF &geometry, qreal scale, const QSize &size )
    {
        KWin::Window *window = effectWindow->window();
        if( !window || !window->windowItem() ) return QImage();

        KWin::RenderDevice *device = KWin::Compositor::self()->primaryDevice();
        if( !device ) return QImage();

        const auto context = device->eglContext();
        if( !context || !context->makeCurrent() ) return QImage();

        const auto texture = KWin::GLTexture::allocate( GL_RGBA8, size );
        if( !texture ) return QImage();
        texture->setContentTransform( KWin::OutputTransform::FlipY );

        KWin::GLFramebuffer framebuffer( texture.get() );
        if( !framebuffer.valid() ) return QImage();

        KWin::RenderTarget renderTarget( &framebuffer );
        KWin::RenderViewport viewport( geometry, scale, renderTarget, QPoint() );

        KWin::ItemRenderer *renderer = KWin::kwinApp()->scene()->renderer( device );
        if( !renderer || !renderer->beginFrame( renderTarget, viewport ) ) return QImage();

        glClearColor( 0.0, 0.0, 0.0, 0.0 );
        glClear( GL_COLOR_BUFFER_BIT );

        // only the window contents: no decoration, no shadow
        KWin::WindowItem *windowItem = window->windowItem();
        const bool rendered = renderer->renderItem( renderTarget, viewport, windowItem, KWin::Scene::PAINT_WINDOW_TRANSFORMED,
            KWin::Region::infinite(), KWin::WindowPaintData{},
            [windowItem]( KWin::Item *item ) { return item == windowItem->decorationItem() || item == windowItem->shadowItem(); },
            {} );
        renderer->endFrame();
        if( !rendered ) return QImage();

        QImage image( size, QImage::Format_RGBA8888_Premultiplied );
        KWin::GLFramebuffer::pushFramebuffer( &framebuffer );
        context->glReadnPixels( 0, 0, size.width(), size.height(), GL_RGBA, GL_UNSIGNED_BYTE, image.sizeInBytes(), image.bits() );
        KWin::GLFramebuffer::popFramebuffer();
        return image;
    }

    //________________________________________________________________
    TitleBarColorEffect::Reading TitleBarColorEffect::readColor( KWin::EffectWindow *effectWindow ) const
    {
        const auto colorReading = []( const QColor &color ) { return Reading{ Reading::Kind::Color, color }; };

        // the point to sample, in global logical coordinates
        const KWin::RectF frame = effectWindow->frameGeometry();
        const KWin::RectF client = effectWindow->clientGeometry();
        if( client.width() < 1 || client.height() < s_sampleY + 1 ) return {};

        const qreal x = std::clamp( frame.x() + s_sampleX, client.x(), client.x() + client.width() - 1 );
        const qreal y = client.y() + s_sampleY;

        /*
        Render a strip across the window contents, from a logical pixel above the sample row to one
        below the lowest tab bar spot (see s_tabSamples), at scale 1 and aligned to whole logical
        pixels, and read its rows. Rendering just the sample pixel at the output scale reads nothing
        at all for some windows at a fractional scale (a Qt widgets dialog at 1.25 did).
        */
        const int left = qFloor( client.x() );
        const int width = qCeil( client.x() + client.width() ) - left;
        constexpr int sampleRow = 1;
        const int height = sampleRow + s_tabSamples*s_tabSampleSpacing + 2;
        const QImage strip = renderContents( effectWindow, KWin::RectF( left, qFloor( y ) - sampleRow, width, height ), 1.0, QSize( width, height ) );
        if( strip.isNull() ) return {};

        const auto colorAt = [&strip, left]( qreal globalX, int row ) -> QColor
        {
            const int column = std::clamp( qFloor( globalX ) - left, 0, strip.width() - 1 );
            return pixelColor( strip.constScanLine( row ) + 4*column );
        };

        const QColor color = colorAt( x, sampleRow );
        if( !color.isValid() ) return {};

        /*
        A colorful sample above spots in the color scheme's window background is the highlight
        line of a tab bar: the titlebar takes the tab bar's color. Checked before the flat band,
        which a row through highlighted tabs need not be.
        */
        KDecoration3::Decoration *decoration = effectWindow->decoration();
        const QColor windowColor = schemeColor( decoration, "schemeWindowColor" );
        if( windowColor.isValid() && isColorful( color ) && !sameColor( color, windowColor ) )
        {
            QColor below;
            for( int i = 1; i <= s_tabSamples; ++i )
            {
                below = colorAt( x, sampleRow + i*s_tabSampleSpacing );
                if( !below.isValid() || !sameColor( below, windowColor ) )
                {
                    below = QColor();
                    break;
                }
            }

            if( below.isValid() ) return colorReading( below );
        }

        // content rather than a toolbar or a header: the titlebar keeps its usual color
        if( !isFlatBand( strip, sampleRow, color ) ) return { Reading::Kind::Content, QColor() };

        /*
        The view background: either a sidebar that reaches up to the titlebar, or a window that is
        a view all along (a canvas, a document, a web page). Only when the color scheme's window
        background shows up further right is it a toolbar next to a sidebar, and the titlebar takes
        the toolbar color.
        */
        const QColor viewColor = schemeColor( decoration, "schemeViewColor" );
        if( !viewColor.isValid() || !sameColor( color, viewColor ) ) return colorReading( color );

        if( !windowColor.isValid() || sameColor( windowColor, viewColor ) ) return colorReading( color );

        for( const qreal fraction : s_toolbarSamples )
        {
            const QColor toolbar = colorAt( client.x() + fraction*client.width(), sampleRow );
            if( toolbar.isValid() && sameColor( toolbar, windowColor ) ) return colorReading( toolbar );
        }

        return colorReading( color );
    }

}
