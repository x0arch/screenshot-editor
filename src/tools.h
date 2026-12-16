#pragma once

#include "document.h"
#include <QIcon>
#include <QKeyEvent>

QString toolName(Tool tool);
QString toolShortcut(Tool tool);
int normalizeShortcutKey(const QKeyEvent *event);

inline constexpr int toolbarIconSize = 22;
enum class EditorAction { Undo, Redo, Copy, Save, Close };
QIcon actionIcon(EditorAction action);
QIcon toolIcon(Tool tool);
QIcon fillIcon();
QIcon eyedropperIcon();
