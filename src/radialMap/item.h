/***********************************************************************
 * SPDX-FileCopyrightText: 2003-2004 Max Howell <max.howell@methylblue.com>
 * SPDX-FileCopyrightText: 2008-2009 Martin Sandsmark <martin.sandsmark@kde.org>
 * SPDX-FileCopyrightText: 2022 Harald Sitter <sitter@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 ***********************************************************************/

#pragma once

#include <memory>

#include <QQuickPaintedItem>
#include <QUrl>

#include "Config.h" // Dirty
#include "map.h"
#include "radialMap.h"

class Folder;
class File;

namespace RadialMap
{
class Segment;

class Item : public QQuickItem
{
    Q_OBJECT
public:
    explicit Item(QQuickItem *parent = nullptr);

public Q_SLOTS:
    void zoomIn();
    void zoomOut();
    void create(const std::shared_ptr<Folder> &tree);
    void invalidate();
    void refresh(Dirty filth);

    void createFromCacheObject(RadialMap::Segment *segment);

private Q_SLOTS:
    void createFromCache(const std::shared_ptr<Folder> &tree);

Q_SIGNALS:
    void invalidated(const QUrl &);
    void folderCreated();

protected:
    bool event(QEvent *event) override;

private:
    QUrl url(const std::shared_ptr<File> &file = {}) const;
    std::shared_ptr<Folder> m_tree = nullptr;
    Map &m_map;
};

} // namespace RadialMap
