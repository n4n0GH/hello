#ifndef hellosettingsprovider_h
#define hellosettingsprovider_h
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

#include "hellodecoration.h"
#include "hellosettings.h"
#include "hello.h"

#include <KSharedConfig>

#include <QObject>
#include <QStringList>

namespace Hello
{

    class SettingsProvider: public QObject
    {

        Q_OBJECT

        public:

        //* destructor
        ~SettingsProvider();

        //* singleton
        static SettingsProvider *self();

        //* internal settings for given decoration
        InternalSettingsPtr internalSettings(Decoration *) const;

        /**
        corner radius used by the KDE-Rounded-Corners ("ShapeCorners") KWin effect,
        or -1 if that effect is not installed or has been disabled
        */
        int cornersEffectRadius( bool active ) const
        { return active ? m_effectRadius : m_effectInactiveRadius; }

        /**
        whether the rounded corners effect reshapes this window: it is running and the window
        is not in its exclusion list. The effect then repaints the window corners, shadow included
        */
        bool cornersEffectShapes( const Decoration * ) const;

        public Q_SLOTS:

        //* reconfigure
        void reconfigure();

        private:

        //* read the configuration of the rounded corners effect
        void readCornersEffect();

        int m_effectRadius = -1;
        int m_effectInactiveRadius = -1;
        QStringList m_effectExclusions;

        //* contructor
        SettingsProvider();

        //* default configuration
        InternalSettingsPtr m_defaultSettings;

        //* exceptions
        InternalSettingsList m_exceptions;

        //* config object
        KSharedConfigPtr m_config;

        //* singleton
        static SettingsProvider *s_self;

    };

}

#endif
