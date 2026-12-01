#pragma once

#include <QStringList>

// Every command except `open` (the window) runs here without a display, so
// the bar widget, scripts, and agents can all drive CPU Boss. Each exits 0 on
// success and 1 on failure, with the error on stderr.
namespace Cli {

// True when `arguments` (without the program name) is a command line handled
// here rather than by the window.
bool handles(const QStringList &arguments);

int run(const QStringList &arguments);

}
