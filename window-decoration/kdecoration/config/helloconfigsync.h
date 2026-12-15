#ifndef helloconfigsync_h
#define helloconfigsync_h

//////////////////////////////////////////////////////////////////////////////
// helloconfigsync.h
// Writes a configuration to disk right away, with the call each KConfig
// version offers for it.
// -------------------
//
// SPDX-License-Identifier: MIT
//////////////////////////////////////////////////////////////////////////////

#include <KConfig>
#include <kconfig_version.h>

#include <QtGlobal>

namespace Hello
{

    //* write the pending changes to disk before returning: KWin is told to read them right after
    inline bool syncConfigNow( KConfig &config )
    {
        // KConfig 6.33 split sync() into syncNow() and syncLater()
        #if KCONFIG_VERSION >= QT_VERSION_CHECK( 6, 33, 0 )
        return config.syncNow();
        #else
        return config.sync();
        #endif
    }

}

#endif
