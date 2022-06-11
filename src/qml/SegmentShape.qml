// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// SPDX-FileCopyrightText: 2022 Harald Sitter <sitter@kde.org>

import QtQuick 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls 2.15 as QQC2
import org.kde.kirigami 2.19 as Kirigami
import org.kde.kcoreaddons 1.0 as KCoreAddons
import QtQuick.Shapes 1.15

import org.kde.filelight 1.0

Shape {
    id: shape

    required property var segment

    property alias item: path.item
    property alias radius: path.radius
    property alias startAngle: path.startAngle
    property alias sweepAngle: path.sweepAngle

    property alias tooltipText: tooltip.text
    property alias showTooltip: tooltip.visible

    property alias strokeColor: path.strokeColor
    property alias fillColor: path.fillColor

    property var segmentUuid: segment.uuid
    property url url: segment.url()

    containsMode: Shape.FillContains

    QQC2.ToolTip {
        id: tooltip
        delay: 0
        parent: shape
        x: mouseyX
        y: mouseyY
        visible: showTooltip
    }

    SegmentShapePath {
        id: path
        item: shape.item
        radius: shape.radius
    }
}
