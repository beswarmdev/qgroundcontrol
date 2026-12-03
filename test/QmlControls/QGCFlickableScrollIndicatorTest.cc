#include "QGCFlickableScrollIndicatorTest.h"

#include <cmath>
#include <memory>

#include <QtQml/QQmlComponent>
#include <QtQml/QQmlEngine>
#include <QtQuick/QQuickItem>

namespace {

constexpr const char* kListQml = R"(
import QtQuick
import QGroundControl.Controls

QGCListView {
    width:  200
    height: 100
    delegate: Item {
        width:  200
        height: 50
    }
}
)";

std::unique_ptr<QQuickItem> createList(QQmlEngine& engine, int rowCount, QString& error)
{
    engine.addImportPath(QStringLiteral("qrc:/qml"));
    // As in the app, ScreenTools exists before any list: created inside a size binding, it would change the font
    // size that binding reads and report a binding loop
    if (!engine.singletonInstance<QObject*>("QGroundControl.Controls", "ScreenTools")) {
        error = QStringLiteral("ScreenTools singleton not available");
        return {};
    }
    QQmlComponent component(&engine);
    component.setData(kListQml, QUrl());
    std::unique_ptr<QObject> object(component.createWithInitialProperties({{QStringLiteral("model"), rowCount}}));
    error = component.errorString();

    auto* const item = qobject_cast<QQuickItem*>(object.get());
    if (!item) {
        if (object) {
            error = QStringLiteral("Root object is not a QQuickItem");
        }
        return {};
    }
    (void) object.release();
    return std::unique_ptr<QQuickItem>(item);
}

QQuickItem* indicator(const QQuickItem* list, int orientation)
{
    const auto children = list->childItems();
    for (QQuickItem* child : children) {
        if (child->property("showIndicator").isValid() && (child->property("orientation").toInt() == orientation)) {
            return child;
        }
    }
    return nullptr;
}

constexpr int kVertical = 0;
constexpr int kHorizontal = 1;

}  // namespace

// The software scene graph renderer rounds every node rectangle to integers, so an infinite indicator size made
// Qt debug builds abort on the first frame of any view holding an empty list
void QGCFlickableScrollIndicatorTest::_emptyListKeepsFiniteGeometry_test()
{
    QQmlEngine engine;
    QString error;
    const auto list = createList(engine, 0, error);
    QVERIFY2(list, qPrintable(error));

    for (const int orientation : {kVertical, kHorizontal}) {
        QQuickItem* const bar = indicator(list.get(), orientation);
        QVERIFY(bar);
        QVERIFY2(std::isfinite(bar->x()) && std::isfinite(bar->y()), qPrintable(QString::number(orientation)));
        QVERIFY2(std::isfinite(bar->width()) && std::isfinite(bar->height()), qPrintable(QString::number(orientation)));
        QVERIFY(!bar->isVisible());
    }
}

void QGCFlickableScrollIndicatorTest::_verticalThumbScalesWithContent_test()
{
    QQmlEngine engine;
    QString error;
    const auto list = createList(engine, 4, error);
    QVERIFY2(list, qPrintable(error));

    QQuickItem* const bar = indicator(list.get(), kVertical);
    QVERIFY(bar);
    QTRY_COMPARE_WITH_TIMEOUT(list->property("contentHeight").toReal(), 200.0, TestTimeout::shortMs());
    QVERIFY(bar->isVisible());
    QCOMPARE(bar->height(), 50.0);
    QCOMPARE(bar->y(), 0.0);
}

UT_REGISTER_TEST(QGCFlickableScrollIndicatorTest, TestLabel::Unit)
