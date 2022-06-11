/***********************************************************************
 * SPDX-FileCopyrightText: 2003-2004 Max Howell <max.howell@methylblue.com>
 * SPDX-FileCopyrightText: 2008-2009 Martin Sandsmark <martin.sandsmark@kde.org>
 * SPDX-FileCopyrightText: 2022 Harald Sitter <sitter@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 ***********************************************************************/

#pragma once

#include "fileTree.h"

#include <QPixmap>
#include <QRectF>
#include <QString>

namespace Filelight
{
class ContextMenuContext;
}

namespace RadialMap
{
class Segment;

class Map : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool valid READ isValid NOTIFY signatureChanged)
    Q_PROPERTY(QRectF rect MEMBER m_rect NOTIFY rectChanged)
    Q_PROPERTY(QList<QVariant> signature READ signature NOTIFY signatureChanged)
    Q_PROPERTY(QString overallSize READ overallSize NOTIFY signatureChanged)
    Q_PROPERTY(uint numberOfChildren READ numberOfChildren NOTIFY signatureChanged)
    friend class Filelight::ContextMenuContext;
    friend class Item;

public:
    static Map *instance()
    {
        static Map map;
        return &map;
    }
    ~Map() override;
    Q_DISABLE_COPY_MOVE(Map)

    bool isValid() const
    {
        return !m_signature.isEmpty() && m_root;
    }

    QString overallSize() const
    {
        return m_root ? m_root->humanReadableSize() : QString();
    }

    uint numberOfChildren() const
    {
        return m_root ? m_root->children() : 0;
    }

    void make(const std::shared_ptr<Folder> &tree, bool = false);
    bool resize(const QRectF &);

    bool isNull() const
    {
        return (m_signature.isEmpty());
    }
    void invalidate();

    qreal height() const
    {
        return m_rect.height();
    }
    qreal width() const
    {
        return m_rect.width();
    }

    Q_INVOKABLE QList<QVariant> signature();
    QVector<QList<Segment *>> rawSignature() const
    {
        return m_signature;
    }

Q_SIGNALS:
    void rectChanged();
    void signatureChanged();

private:
    Map();
    void colorise();
    void setRingBreadth();
    void findVisibleDepth(const std::shared_ptr<Folder> &dir, uint currentDepth = 0);
    bool build(const std::shared_ptr<Folder> &dir, const uint depth = 0, uint a_start = 0, const uint a_end = 5760);

    QVector<QList<Segment *>> m_signature;

    std::shared_ptr<Folder> m_root;
    uint m_minSize{};
    QVector<FileSize> m_limits;
    QRectF m_rect;
    uint m_visibleDepth; /// visible level depth of system
    int m_ringBreadth;
    uint m_innerRadius; /// radius of inner circle

    uint MAP_2MARGIN;
};
} // namespace RadialMap
