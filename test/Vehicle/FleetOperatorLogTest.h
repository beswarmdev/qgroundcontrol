#pragma once

#include <QtCore/QTemporaryDir>
#include <QtCore/QVariant>

#include "FleetTestBase.h"

/// FleetOperatorLog: the CSV file of the day and the entries that the fleet commands leave in it
class FleetOperatorLogTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testRecordWritesCsv();
    void _testFleetCommandIsRecorded();
    void _testReplacedAndStoppedCommandsAreRecorded();

private:
    QString _todayFile() const;
    static QString _resultOf(const QString& action, int fromRow);

    QTemporaryDir _directory;
    QVariant _savedAttempts;
};
