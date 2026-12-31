#include "appshell.h"
#include "connection.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QStringList>

namespace {
void loadLocalEnvironment()
{
    QStringList candidates;
    QDir current(QCoreApplication::applicationDirPath());
    for (int i=0; i<6; ++i) {
        candidates.append(current.filePath(QStringLiteral(".env")));
        if (!current.cdUp()) break;
    }
    QDir working(QDir::currentPath());
    candidates.append(working.filePath(QStringLiteral(".env")));
    for (const QString &path : candidates) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
        while (!file.atEnd()) {
            const QString line=QString::fromUtf8(file.readLine()).trimmed();
            if (line.isEmpty() || line.startsWith('#')) continue;
            const qsizetype split=line.indexOf('=');
            if (split<1) continue;
            const QByteArray key=line.left(split).trimmed().toUtf8();
            QString value=line.mid(split+1).trimmed();
            if (value.size()>=2 && ((value.startsWith('\"')&&value.endsWith('\"'))||(value.startsWith('\'')&&value.endsWith('\'')))) value=value.mid(1,value.size()-2);
            if (qEnvironmentVariableIsEmpty(key.constData())) qputenv(key.constData(),value.toUtf8());
        }
        break;
    }
}
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("DriveFlow Reservations"));
    app.setOrganizationName(QStringLiteral("DriveFlow"));
    loadLocalEnvironment();

    QFile styleFile(QStringLiteral(":/styles/style.qss"));
    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text))
        app.setStyleSheet(QString::fromUtf8(styleFile.readAll()));

    QString databaseMessage;
    const bool connected = DatabaseConnection::open(&databaseMessage);
    AppShell window(connected, databaseMessage);
    window.show();
    return app.exec();
}
