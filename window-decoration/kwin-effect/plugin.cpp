/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "titlebarcoloreffect.h"

namespace Hello
{
    KWIN_EFFECT_FACTORY_SUPPORTED(TitleBarColorEffect, "metadata.json", return TitleBarColorEffect::supported();)
}

#include "plugin.moc"
