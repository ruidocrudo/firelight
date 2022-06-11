// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// SPDX-FileCopyrightText: 2022 Harald Sitter <sitter@kde.org>

#pragma once

#include <QAbstractListModel>

#include "radialMap.h"

class SegmentModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum class Role {
        Name = Qt::UserRole,
        Fake,
        Color,
        Start,
        Length,
        ModelData,
    };
    Q_ENUM(Role)

#warning either refactor or throw away
    using QAbstractListModel::QAbstractListModel;

    void setSignature(const QList<RadialMap::Segment *> &segments)
    {
        qDebug() << "!!!!!!!!!!!!!!!!!!!!!!! " << segments.size();
        beginResetModel();
        m_list.clear();
        for (const auto &segment : segments) {
            Q_ASSERT(segment);
            m_list.append(QPointer<RadialMap::Segment>(segment));
        }
        endResetModel();
        Q_EMIT signatureChanged();
    }
    Q_SIGNAL void signatureChanged();

    [[nodiscard]] int rowCount(const QModelIndex &parent) const override
    {
        Q_UNUSED(parent);
        return m_list.count();
    }

    [[nodiscard]] QVariant data(const QModelIndex &index, int intRole) const override
    {
        qDebug() << "!!!!!!!!!!!!!!!!!!!!!!! " << index << intRole;
        if (!index.isValid()) {
            return {};
        }

        // if (intRole <= Qt::UserRole) {
        //     switch (static_cast<Qt::ItemDataRole>(intRole)) {
        //     case Qt::DisplayRole:
        //         return m_list.at(index.row());
        //     default:
        //         return {};
        //     }
        // }

        auto segment = m_list.at(index.row());
        if (!segment) {
            return {};
        }
        QQmlEngine::setObjectOwnership(segment, QQmlEngine::CppOwnership);

        switch (static_cast<Role>(intRole)) {
        case Role::Name:
            return segment->displayName();
        case Role::Fake:
            return segment->isFake();
        case Role::Color:
            return segment->color();
        case Role::Start:
            return segment->start();
        case Role::Length:
            return segment->length();
        case Role::ModelData:
            qDebug() << QVariant::fromValue(segment.data());
            return QVariant::fromValue(segment.data());
        }

        return {};
    }

    [[nodiscard]] QHash<int, QByteArray> roleNames() const override
    {
        static QHash<int, QByteArray> roles;
        if (!roles.isEmpty()) {
            qDebug() << roles;
            return roles;
        }

        roles = QAbstractListModel::roleNames();
        const QMetaEnum roleEnum = QMetaEnum::fromType<Role>();
        for (int i = 0; i < roleEnum.keyCount(); ++i) {
            const int value = roleEnum.value(i);
            Q_ASSERT(value != -1);
            qDebug() << value;
            roles[static_cast<int>(value)] = QByteArray("ROLE_") + roleEnum.valueToKey(value);
        }
        roles[static_cast<int>(Role::ModelData)] = "modelData";
        qDebug() << roles;
        return roles;
    }

private:
    QList<QPointer<RadialMap::Segment>> m_list;
};
