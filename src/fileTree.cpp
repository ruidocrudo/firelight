/***********************************************************************
 * SPDX-FileCopyrightText: 2003-2004 Max Howell <max.howell@methylblue.com>
 * SPDX-FileCopyrightText: 2008-2009 Martin Sandsmark <martin.sandsmark@kde.org>
 * SPDX-FileCopyrightText: 2017 Harald Sitter <sitter@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 ***********************************************************************/

#include "fileTree.h"

#include <QDir>
#include <QUrl>
#include <QFile>
#include <QDebug>

QString File::displayName() const
{
    const QString decodedName = QString::fromUtf8(m_name);
    return url().isLocalFile() ? QDir::toNativeSeparators(decodedName) : decodedName;
}

QString File::displayPath(const Folder *root) const
{
    // Use QUrl to sanitize the path for display and then run it through
    // QDir to make sure we use native path separators.
    const QUrl url = this->url(root);
    const QString cleanPath = url.toDisplayString(QUrl::PreferLocalFile | QUrl::NormalizePathSegments);
    return url.isLocalFile() ? QDir::toNativeSeparators(cleanPath) : cleanPath;
}

QUrl File::url(const Folder *root) const
{
    QString path;

    if (root == this) {
        root = nullptr; // prevent returning empty string when there is something we could return
    }

    for (const File *d = this; d != root && d; d = d->parent()) {
        path.prepend(QString::fromUtf8(d->name8Bit()));
    }

    return QUrl::fromUserInput(path, QString(), QUrl::AssumeLocalFile);
}

Folder *Folder::loadFromFile(const QString &filePath)
{
    QFile in(filePath);
    if (!in.open(QIODevice::ReadOnly)) {
        qWarning() << in.fileName() << in.errorString();
        return nullptr;
    }

    Folder *root = nullptr;
    Folder *currentDir = nullptr;

    while (!in.atEnd()) {
        QByteArray line = in.readLine();
        line.chop(1); // trim newline
        if (line.startsWith(">")) {
            Folder *newDir = new Folder(qstrdup(line.mid(1).constData()));
            if (!root) {
                root = newDir;
            }
            if (currentDir) {
                currentDir->append(newDir);
            }
            currentDir = newDir;
            qDebug() << "Enter dir" << line.mid(1);
            continue;
        }
        if (!currentDir) {
            qWarning() << "Corrupt file, no current dir when parsing non-entering";
            break;
        }

        if (line == "<") {
            qDebug() << "Exit dir";
            currentDir = currentDir->parent();
            continue;
        }
        int sep1 = line.indexOf('\t');
        if (sep1 == -1) {
            qWarning() << "Missing first separator" << line;
            break;
        }
        int sep2 = line.indexOf('\t', sep1+1);
        if (sep2 == -1) {
            qWarning() << "Missing second separator" << line;
            break;
        }
        bool ok;
        qulonglong size = line.mid(0, sep1).toULongLong(&ok);
        if (!ok) {
            qWarning() << "Invalid size" << line.mid(0, sep1);
            break;
        }
        qulonglong lastModified = line.mid(sep1 + 1, sep2 - sep1).toULongLong(&ok);
        if (!ok) {
            qWarning() << "Invalid lastModified" << line.mid(sep1 + 1, sep2 - sep1);
            break;
        }
        currentDir->append(QByteArray::fromPercentEncoding(line.mid(sep2+1)).constData(), size);
        //const QString name = QString::fromLocal8Bit(QByteArray::fromPercentEncoding(line.mid(sep2+1)));
        //qDebug() << size << lastModified << name;
    }

    return root;

}
