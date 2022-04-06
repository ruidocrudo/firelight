// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// SPDX-FileCopyrightText: 2022 Harald Sitter <sitter@kde.org>

#include "overviewWidget.h"

#include <QHBoxLayout>
#include <QStandardPaths>
#include <QToolButton>

#include <KActionCollection>
#include <KIconLoader>

Filelight::OverviewWidget::OverviewWidget(KActionCollection *actionCollection, QWidget *parent)
    : QWidget(parent)
{
    auto layout = new QHBoxLayout(this);
    setLayout(layout);

    layout->addSpacerItem(new QSpacerItem(0, 0, QSizePolicy::Expanding));

    addAction(actionCollection->action(QStringLiteral("scan_folder")));
    addAction(actionCollection->action(QStringLiteral("scan_home")));
    static const bool inSandbox =
        !(QStandardPaths::locate(QStandardPaths::RuntimeLocation, QLatin1String("flatpak-info")).isEmpty() ||
          qEnvironmentVariableIsSet("SNAP"));
    if (!inSandbox) {
        addAction(actionCollection->action(QStringLiteral("scan_root")));
    }

    layout->addSpacerItem(new QSpacerItem(0, 0, QSizePolicy::Expanding));
}

void Filelight::OverviewWidget::addAction(QAction *action)
{
    auto button = new QToolButton(this);
    button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    button->setIconSize(QSize(KIconLoader::SizeHuge, KIconLoader::SizeHuge));
    button->setDefaultAction(action);
    layout()->addWidget(button);
}
