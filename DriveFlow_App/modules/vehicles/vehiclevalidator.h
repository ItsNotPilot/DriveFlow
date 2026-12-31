#pragma once

#include "formerrors.h"

#include <QVariantMap>

class VehicleValidator final
{
public:
    static FieldErrors validate(const QVariantMap &vehicle);
};
