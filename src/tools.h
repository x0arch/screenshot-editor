#pragma once

#include "document.h"
#include <QIcon>
#include <QKeyEvent>

QString toolName(Tool tool);
QString toolShortcut(Tool tool);
int normalizeShortcutKey(const QKeyEvent *event);
QIcon toolIcon(Tool tool);
QIcon fillIcon();
QIcon eyedropperIcon();
