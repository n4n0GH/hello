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
        const QColor color = readColor( window );

        /*
        Some apps show pure black where they have not drawn yet in their first frame (System
        Settings does, right below the titlebar): do not flash a black titlebar for that. A window
        that is black there gets its color from the next sample, moments later.
        */
        if( color.isValid() && color != QColor( Qt::black ) ) deliver( window, color );
        scheduleSample( window );
    }

    //________________________________________________________________
    void TitleBarColorEffect::deliver( KWin::EffectWindow *window, const QColor &color )
    {
        KDecoration3::Decoration *decoration = window->decoration();
        if( !isHelloDecoration( decoration ) ) return;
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

        const QColor color = readColor( window );
        if( !color.isValid() )
        {
            // nothing drawn there yet
            if( ++it->attempts < s_maxAttempts ) it->timer->start( s_retryDelay );
            else cancel( window );
            return;
        }

        cancel( window );
        deliver( window, color );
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
    QColor TitleBarColorEffect::readColor( KWin::EffectWindow *effectWindow ) const
    {
        // the point to sample, in global logical coordinates
        const KWin::RectF frame = effectWindow->frameGeometry();
        const KWin::RectF client = effectWindow->clientGeometry();
        if( client.width() < 1 || client.height() < s_sampleY + 1 ) return QColor();

        const qreal x = std::clamp( frame.x() + s_sampleX, client.x(), client.x() + client.width() - 1 );
        const qreal y = client.y() + s_sampleY;

        /*
        Render the 3x3 logical pixels around the point at scale 1, aligned to whole logical pixels,
        and take the one in the middle. Rendering just that one pixel at the output scale reads
        nothing at all for some windows at a fractional scale (a Qt widgets dialog at 1.25 did).
        */
        const QPoint origin( qFloor( x ) - 1, qFloor( y ) - 1 );
        const QImage image = renderContents( effectWindow, KWin::RectF( origin.x(), origin.y(), 3, 3 ), 1.0, QSize( 3, 3 ) );
        if( image.isNull() ) return QColor();

        const uchar *pixel = image.constScanLine( 1 ) + 4;
        const int r = pixel[0], g = pixel[1], b = pixel[2], a = pixel[3];

        // below this alpha the window has not drawn anything there
        if( a < s_minAlpha ) return QColor();

        // the titlebar itself is opaque, so a translucent window just gives its color: undo the premultiplied alpha
        const auto unpremultiply = [a]( int value ) { return std::clamp( value*255/a, 0, 255 ); };
        return QColor( unpremultiply( r ), unpremultiply( g ), unpremultiply( b ) );
    }

}
