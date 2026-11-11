#include "helloconfigwidget.h"

#include <KPluginFactory>

K_PLUGIN_CLASS_WITH_JSON( Hello::ConfigWidget, "kcm_hellodecoration.json" )

#include "kcm_hellodecoration.moc"
