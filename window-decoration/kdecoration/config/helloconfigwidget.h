#ifndef helloconfigwidget_h
#define helloconfigwidget_h
//////////////////////////////////////////////////////////////////////////////
// helloconfigurationui.h
// -------------------
//
// Copyright (c) 2009 Hugo Pereira Da Costa <hugo.pereira@free.fr>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to
// deal in the Software without restriction, including without limitation the
// rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
// sell copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
// FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
// IN THE SOFTWARE.
//////////////////////////////////////////////////////////////////////////////

#include "ui_helloconfigurationui.h"
#include "helloexceptionlistwidget.h"
#include "hellosettings.h"
#include "hello.h"

#include <KCModule>
#include <KSharedConfig>

#include <QWidget>
#include <QSharedPointer>

namespace Hello
{

    //_____________________________________________
    class ConfigWidget: public KCModule
    {

        Q_OBJECT

        public:

        //* constructor
        explicit ConfigWidget( QObject* parent, const KPluginMetaData& data, const QVariantList& args );

        //* destructor
        virtual ~ConfigWidget() = default;

        //* default
        void defaults() override;

        //* load configuration
        void load() override;

        //* save configuration
        void save() override;

        protected Q_SLOTS:

        //* update changed state
        virtual void updateChanged();

        protected:

        //* set changed state
        void setChanged( bool );

        //* keep the dialog hosting the settings at least as wide as the settings
        bool eventFilter( QObject*, QEvent* ) override;

        private:

        //*@name the KWin effect that takes the titlebar color from the window contents
        //@{
        static QString titleBarColorEffectId()
        { return QStringLiteral( "hellotitlebarcolor" ); }

        static bool titleBarColorEffectInstalled();

        //* turn the effect on in KWin, in case it was turned off
        static void enableTitleBarColorEffect();
        //@}

        //* whether the KDE-Rounded-Corners effect is installed and turned on
        static bool cornersEffectEnabled();

        //* the narrowest the settings can be without cutting anything off
        void updateMinimumWidth();

        //* make the window hosting the settings at least as wide as updateMinimumWidth() asks
        void fitHostWindow();

        //* ui
        Ui_HelloConfigurationUI m_ui;

        //* kconfiguration object
        KSharedConfig::Ptr m_configuration;

        //* internal exception
        InternalSettingsPtr m_internalSettings;

        //* changed state
        bool m_changed;

    };

}

#endif
