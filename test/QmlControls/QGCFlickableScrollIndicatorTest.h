#pragma once

#include "UnitTest.h"

class QGCFlickableScrollIndicatorTest : public UnitTest
{
    Q_OBJECT

private slots:
    void _emptyListKeepsFiniteGeometry_test();
    void _verticalThumbScalesWithContent_test();
};
