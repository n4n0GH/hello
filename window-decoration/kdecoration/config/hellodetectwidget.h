#ifndef hellodetectwidget_h
#define hellodetectwidget_h

//////////////////////////////////////////////////////////////////////////////
// hellodetectwidget.h
// Asks KWin to let the user pick a window and reports its properties.
// Replaces the old X11 pointer-grab implementation, which cannot work on
// Wayland. Based on Breeze's DetectDialog.
// -------------------
//
// SPDX-FileCopyrightText: 2009 Hugo Pereira Da Costa <hugo.pereira@free.fr>
//
// SPDX-License-Identifier: MIT
//////////////////////////////////////////////////////////////////////////////

#include <QObject>
#include <QVariantMap>

namespace Hello
{

    class DetectDialog: public QObject
    {

        Q_OBJECT

        public:

        //* constructor
        explicit DetectDialog( QObject* parent = nullptr );

        //* let the user select a window, then read its properties
        void detect();

        //* window properties
        QVariantMap properties() const
        { return m_properties; }

        Q_SIGNALS:

        void detectionDone( bool );

        private:

        //* properties
        QVariantMap m_properties;

    };

}

#endif
