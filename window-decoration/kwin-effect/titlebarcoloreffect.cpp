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

#include <QTimer>

#include <algorithm>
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
        if( color.isValid() ) deliver( window, color );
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
    QColor TitleBarColorEffect::readColor( KWin::EffectWindow *effectWindow ) const
    {
        KWin::Window *window = effectWindow->window();
        if( !window || !window->windowItem() ) return QColor();

        // the point to sample, in global logical coordinates
        const KWin::RectF frame = effectWindow->frameGeometry();
        const KWin::RectF client = effectWindow->clientGeometry();
        if( client.width() < 1 || client.height() < s_sampleY + 1 ) return QColor();

        const qreal x = std::clamp( frame.x() + s_sampleX, client.x(), client.x() + client.width() - 1 );
        const qreal y = client.y() + s_sampleY;
        const KWin::RectF geometry( x, y, 1, 1 );

        KWin::RenderDevice *device = KWin::Compositor::self()->primaryDevice();
        if( !device ) return QColor();

        const auto context = device->eglContext();
        if( !context || !context->makeCurrent() ) return QColor();

        // one logical pixel of the window, at its native resolution
        const qreal scale = window->targetScale();
        const int nativeSize = std::max( 1, qRound( scale ) );
        const auto texture = KWin::GLTexture::allocate( GL_RGBA8, QSize( nativeSize, nativeSize ) );
        if( !texture ) return QColor();
        texture->setContentTransform( KWin::OutputTransform::FlipY );

        KWin::GLFramebuffer framebuffer( texture.get() );
        if( !framebuffer.valid() ) return QColor();

        KWin::RenderTarget renderTarget( &framebuffer );
        KWin::RenderViewport viewport( geometry, scale, renderTarget, QPoint() );

        KWin::ItemRenderer *renderer = KWin::kwinApp()->scene()->renderer( device );
        if( !renderer || !renderer->beginFrame( renderTarget, viewport ) ) return QColor();

        glClearColor( 0.0, 0.0, 0.0, 0.0 );
        glClear( GL_COLOR_BUFFER_BIT );

        // only the window contents: no decoration, no shadow
        KWin::WindowItem *windowItem = window->windowItem();
        const bool rendered = renderer->renderItem( renderTarget, viewport, windowItem, KWin::Scene::PAINT_WINDOW_TRANSFORMED,
            KWin::Region::infinite(), KWin::WindowPaintData{},
            [windowItem]( KWin::Item *item ) { return item == windowItem->decorationItem() || item == windowItem->shadowItem(); },
            {} );
        renderer->endFrame();
        if( !rendered ) return QColor();

        std::vector<uchar> pixels( nativeSize*nativeSize*4 );
        KWin::GLFramebuffer::pushFramebuffer( &framebuffer );
        context->glReadnPixels( 0, 0, nativeSize, nativeSize, GL_RGBA, GL_UNSIGNED_BYTE, pixels.size(), pixels.data() );
        KWin::GLFramebuffer::popFramebuffer();

        // average, in case of a scaled window, and undo the premultiplied alpha
        int r = 0, g = 0, b = 0, a = 0;
        for( size_t i = 0; i < pixels.size(); i += 4 )
        {
            r += pixels[i];
            g += pixels[i + 1];
            b += pixels[i + 2];
            a += pixels[i + 3];
        }

        const int count = nativeSize*nativeSize;
        a /= count;
        if( a < s_minAlpha ) return QColor();

        // the titlebar itself is opaque, so a translucent window just gives its color
        const auto unpremultiply = [a, count]( int sum ) { return std::clamp( sum/count*255/a, 0, 255 ); };
        return QColor( unpremultiply( r ), unpremultiply( g ), unpremultiply( b ) );
    }

}
