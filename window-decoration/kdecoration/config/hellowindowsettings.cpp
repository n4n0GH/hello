/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

/*
The window specific overrides of one window, from the window menu: the hellowindowsettings KWin
script adds "hello. Window Settings…" to the menu, which calls configure() here over D-Bus. The
session bus starts this helper for that call (org.kde.hello.WindowSettings.service), it shows the
exception dialog for the window, saves the result and quits.
*/

#include "hello.h"
#include "helloconfigsync.h"
#include "helloexceptiondialog.h"
#include "helloexceptionlist.h"
#include "hellosettings.h"

#include <KLocalizedString>
#include <KSharedConfig>

#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QTimer>

namespace Hello
{

    class WindowSettings : public QObject
    {
        Q_OBJECT
        Q_CLASSINFO( "D-Bus Interface", "org.kde.hello.WindowSettings" )

        public:
        using QObject::QObject;

        public Q_SLOTS:

        //* show the window specific overrides of a window, by the window's properties as KWin has them
        Q_SCRIPTABLE void configure( const QString &resourceName, const QString &resourceClass, const QString &caption )
        {
            m_called = true;

            // one window at a time: bring up the dialog that is open already
            if( m_dialog )
            {
                m_dialog->raise();
                m_dialog->activateWindow();
                return;
            }

            // not from within the D-Bus call, which should return at once
            QTimer::singleShot( 0, this, [this, resourceName, resourceClass, caption]() { show( resourceName, resourceClass, caption ); } );
        }

        public:

        //* whether configure() was called
        bool called() const
        { return m_called; }

        private:

        void show( const QString &resourceName, const QString &resourceClass, const QString &caption )
        {
            const KSharedConfig::Ptr config = KSharedConfig::openConfig( QStringLiteral( "hellorc" ) );
            ExceptionList list;
            list.readConfig( config );
            InternalSettingsList exceptions = list.get();

            // the exception the decoration uses for this window (see SettingsProvider::internalSettings())
            const QString windowClass = resourceName + QLatin1Char( ' ' ) + resourceClass;
            InternalSettingsPtr exception;
            for( const auto &candidate : std::as_const( exceptions ) )
            {
                if( !candidate->enabled() || candidate->exceptionPattern().isEmpty() ) continue;

                const QString value = candidate->exceptionType() == InternalSettings::ExceptionWindowTitle ? caption : windowClass;
                const QRegularExpression rx( candidate->exceptionPattern() );
                if( rx.isValid() && rx.match( value ).hasMatch() )
                {
                    exception = candidate;
                    break;
                }
            }

            // none yet: a new one, starting from the general settings, for the window's class
            const bool isNew = !exception;
            if( isNew )
            {
                exception = InternalSettingsPtr( new InternalSettings() );
                exception->load();
                exception->setExceptionType( InternalSettings::ExceptionWindowClassName );
                exception->setExceptionPattern( resourceClass );
            }

            m_dialog = new ExceptionDialog( nullptr );
            m_dialog->setWindowTitle( isNew ? i18n( "New Exception - Hello Settings" ) : i18n( "Edit Exception - Hello Settings" ) );
            m_dialog->setException( exception );

            bool accepted = m_dialog->exec() == QDialog::Accepted;
            if( accepted ) m_dialog->save();

            // as the settings' exception list does: insist on a pattern that works
            while( accepted && ( exception->exceptionPattern().isEmpty() || !QRegularExpression( exception->exceptionPattern() ).isValid() ) )
            {
                QMessageBox::warning( m_dialog, i18n( "Warning - Hello Settings" ), i18n( "Regular Expression syntax is incorrect" ) );
                m_dialog->setException( exception );
                accepted = m_dialog->exec() == QDialog::Accepted;
                if( accepted ) m_dialog->save();
            }

            delete m_dialog;

            if( accepted )
            {
                if( isNew ) exceptions.append( exception );
                ExceptionList( exceptions ).writeConfig( config );
                syncConfigNow( *config );

                // have KWin and the decoration read the settings again, as the settings module does
                QDBusConnection::sessionBus().send( QDBusMessage::createSignal( QStringLiteral( "/KWin" ), QStringLiteral( "org.kde.KWin" ), QStringLiteral( "reloadConfig" ) ) );
            }

            qApp->quit();
        }

        QPointer<ExceptionDialog> m_dialog;
        bool m_called = false;
    };

}

int main( int argc, char **argv )
{
    QApplication app( argc, argv );
    app.setApplicationName( QStringLiteral( "hello-window-settings" ) );
    app.setQuitOnLastWindowClosed( false );
    KLocalizedString::setApplicationDomain( "hello_kwin_deco" );

    Hello::WindowSettings windowSettings;
    QDBusConnection bus = QDBusConnection::sessionBus();
    if( !bus.registerObject( QStringLiteral( "/WindowSettings" ), &windowSettings, QDBusConnection::ExportScriptableSlots )
        || !bus.registerService( QStringLiteral( "org.kde.hello.WindowSettings" ) ) )
    { return 1; }

    // started by hand, or the call got lost: do not linger
    QTimer::singleShot( 30000, &app, [&windowSettings]() { if( !windowSettings.called() ) qApp->quit(); } );

    return app.exec();
}

#include "hellowindowsettings.moc"
