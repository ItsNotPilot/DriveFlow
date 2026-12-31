#pragma once

#include <QVariantMap>

class QString;

class VehicleDossier final
{
public:
    static bool create(qint64 vehicleId, const QVariantMap &vehicle,
                       QString *pdfPath, QString *qrPath, QString *error = nullptr);
};
