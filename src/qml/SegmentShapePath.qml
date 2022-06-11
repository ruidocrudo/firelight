// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// SPDX-FileCopyrightText: 2022 Harald Sitter <sitter@kde.org>

import QtQuick 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls 2.15 as QQC2
import org.kde.kirigami 2.19 as Kirigami
import org.kde.kcoreaddons 1.0 as KCoreAddons
import QtQuick.Shapes 1.15

import org.kde.filelight 1.0

ShapePath {
    id: path

    required property var item
    required property var radius
    required property var startAngle
    required property var sweepAngle

    strokeWidth: Kirigami.Units.smallSpacing / 2
    capStyle: ShapePath.FlatCap

    startX: item.width / 2
    startY: item.height / 2

    PathAngleArc {
        id: arc
        moveToStart: false // draw line from startX/Y to start of arc
        centerX: item.width / 2
        centerY: item.height / 2
        radiusX: path.radius
        radiusY: radiusX
        startAngle: path.startAngle
        sweepAngle: path.sweepAngle
    }

    PathLine { // draw line from end of arc to center again
        x: item.width / 2
        y: item.height / 2
    }
}
