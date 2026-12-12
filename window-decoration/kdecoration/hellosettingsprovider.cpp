/*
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

#include "hellosettingsprovider.h"

#include "helloexceptionlist.h"

#include <KDecoration3/DecoratedWindow>

#include <KConfigGroup>

#include <QCoreApplication>
#include <QFileInfo>
#include <QRegularExpression>

namespace Hello
{

    SettingsProvider *SettingsProvider::s_self = nullptr;

    //__________________________________________________________________
    SettingsProvider::SettingsProvider():
        m_config( KSharedConfig::openConfig( QStringLiteral("hellorc") ) )
    { reconfigure(); }

    //__________________________________________________________________
    SettingsProvider::~SettingsProvider()
    { s_self = nullptr; }

    //__________________________________________________________________
    SettingsProvider *SettingsProvider::self()
    {
        // TODO: this is not thread safe!
        if (!s_self)
        { s_self = new SettingsProvider(); }

        return s_self;
    }

    //__________________________________________________________________
    void SettingsProvider::reconfigure()
    {
        if( !m_defaultSettings )
        {
            m_defaultSettings = InternalSettingsPtr(new InternalSettings());
            m_defaultSettings->setCurrentGroup( QStringLiteral("Windeco") );
        }

        m_defaultSettings->load();

        ExceptionList exceptions;
        exceptions.readConfig( m_config );
        m_exceptions = exceptions.get();

        readCornersEffect();

    }

    //__________________________________________________________________
    void SettingsProvider::readCornersEffect()
    {
        m_effectRadius = -1;
        m_effectInactiveRadius = -1;
        m_effectExclusions.clear();

        // is the effect there at all?
        static const QString pluginId = QStringLiteral( "kwin4_effect_shapecorners" );
        bool installed = false;
        const auto paths = QCoreApplication::libraryPaths();
        for( const QString& path : paths )
        {
            if( QFileInfo::exists( path + QStringLiteral( "/kwin/effects/plugins/" ) + pluginId + QStringLiteral( ".so" ) ) )
            { installed = true; break; }
        }
        if( !installed ) return;

        // has it been turned off in the desktop effects settings?
        auto kwinrc = KSharedConfig::openConfig( QStringLiteral( "kwinrc" ), KConfig::NoGlobals );
        kwinrc->reparseConfiguration();
        if( !kwinrc->group( QStringLiteral( "Plugins" ) ).readEntry( pluginId + QStringLiteral( "Enabled" ), true ) ) return;

        // same keys and defaults as the effect itself
        const KConfigGroup group = kwinrc->group( QStringLiteral( "Round-Corners" ) );
        m_effectRadius = group.readEntry( "Size", 10 );
        m_effectInactiveRadius = group.readEntry( "InactiveCornerRadius", 10 );
        m_effectExclusions = group.readEntry( "Exclusions", QStringList() );
    }

    //__________________________________________________________________
    bool SettingsProvider::cornersEffectShapes( const Decoration *decoration ) const
    {
        if( m_effectRadius < 0 ) return false;

        // the effect skips windows whose class contains one of its exclusions
        const QString windowClass = decoration->window()->windowClass();
        for( const QString& exclusion : m_effectExclusions )
        {
            if( !exclusion.isEmpty() && windowClass.contains( exclusion, Qt::CaseInsensitive ) ) return false;
        }
        return true;
    }

    //__________________________________________________________________
    InternalSettingsPtr SettingsProvider::internalSettings( Decoration *decoration ) const
    {

        QString windowTitle;
        QString windowClass;

        for( const auto& internalSettings : std::as_const( m_exceptions ) )
        {

            // discard disabled exceptions
            if( !internalSettings->enabled() ) continue;

            // discard exceptions with empty exception pattern
            if( internalSettings->exceptionPattern().isEmpty() ) continue;

            /*
            decide which value is to be compared
            to the regular expression, based on exception type
            */
            QString value;
            switch( internalSettings->exceptionType() )
            {
                case InternalSettings::ExceptionWindowTitle:
                value = windowTitle.isEmpty() ? ( windowTitle = decoration->window()->caption() ) : windowTitle;
                break;

                default:
                case InternalSettings::ExceptionWindowClassName:
                value = windowClass.isEmpty() ? ( windowClass = decoration->window()->windowClass() ) : windowClass;
                break;
            }

            // check matching
            const QRegularExpression rx( internalSettings->exceptionPattern() );
            if( rx.isValid() && rx.match( value ).hasMatch() )
            { return internalSettings; }

        }

        return m_defaultSettings;

    }

}
