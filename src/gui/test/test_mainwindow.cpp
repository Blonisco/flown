#include "core/model/context.h"
#include "core/model/resource.h"
#include "core/storage/resource_store.h"
#include "gui/mainwindow.h"

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QListWidget>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QtTest>

using flown::model::Context;
using flown::model::Resource;
using flown::storage::ResourceStore;

class MainWindowTest : public QObject {
    Q_OBJECT
private slots:
    void opensDoubleClickedResourceFromSelectedContext();
    void filtersDetailsAndOpensWholeContext();
};

void MainWindowTest::opensDoubleClickedResourceFromSelectedContext()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dbPath = dir.filePath("catalog.sqlite");
    const QUuid firstContext = QUuid::createUuid(), secondContext = QUuid::createUuid();
    const QUuid firstResource = QUuid::createUuid(), secondResource = QUuid::createUuid();
    const QUrl firstUrl("https://example.com/first");
    const QUrl secondUrl("https://example.com/second");
    {
        ResourceStore store(dbPath);
        QVERIFY2(store.isOpen(), qPrintable(store.lastError()));
        QVERIFY(store.saveContext(Context(firstContext, "A")));
        QVERIFY(store.saveContext(Context(secondContext, "B")));
        QVERIFY(store.saveResource({firstResource, Resource::Type::Url, firstUrl, "First"}));
        QVERIFY(store.saveResource({secondResource, Resource::Type::Url, secondUrl, "Second"}));
        QVERIFY(store.addResourceToContext(firstContext, firstResource));
        QVERIFY(store.addResourceToContext(secondContext, secondResource));
    }

    QUrl opened;
    int calls = 0;
    MainWindow window(nullptr, dbPath, [&](const QUrl &url) {
        opened = url;
        ++calls;
        return true;
    });
    window.show();
    QCoreApplication::processEvents();
    auto *contexts = window.findChild<QListWidget *>("contextList");
    auto *resources = window.findChild<QTreeWidget *>("resourceList");
    QVERIFY(contexts);
    QVERIFY(resources);
    QCOMPARE(contexts->count(), 2);
    QCOMPARE(resources->topLevelItemCount(), 1);
    QCOMPARE(resources->topLevelItem(0)->text(0), QString("First"));

    contexts->setCurrentRow(1);
    QCOMPARE(resources->topLevelItemCount(), 1);
    QCOMPARE(resources->topLevelItem(0)->text(0), QString("Second"));
    QCoreApplication::processEvents();
    const QRect row = resources->visualItemRect(resources->topLevelItem(0));
    QVERIFY(row.isValid());
    QTest::mouseClick(resources->viewport(), Qt::LeftButton, {}, row.center());
    QTest::mouseDClick(resources->viewport(), Qt::LeftButton, {}, row.center());
    QCOMPARE(calls, 1);
    QCOMPARE(opened, secondUrl);
    QVERIFY(window.statusBar()->currentMessage().contains("Second"));
}

void MainWindowTest::filtersDetailsAndOpensWholeContext()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("test.sqlite");
    ResourceStore store(path);
    const auto id = QUuid::createUuid();
    QVERIFY(store.saveContext(Context(id, "Flown 开发")));
    QVERIFY(store.saveResourceInContext(id, {QUuid::createUuid(), Resource::Type::Directory,
                                            QUrl::fromLocalFile(dir.path()), "项目源码"}));
    QVERIFY(store.saveResourceInContext(id, {QUuid::createUuid(), Resource::Type::Url,
                                            QUrl("https://example.org/docs"), "开发文档"}));
    int calls = 0;
    MainWindow window(nullptr, path, [&](const QUrl &) { ++calls; return true; });
    window.show();
    QCoreApplication::processEvents();
    auto *search = window.findChild<QLineEdit *>("search");
    auto *open = window.findChild<QPushButton *>("openSelected");
    QVERIFY(search && open);
    QCOMPARE(window.findChild<QListWidget *>("contextList")->count(), 1);
    QCOMPARE(window.findChild<QLabel *>("memberships")->text(), QString("Flown 开发"));
    for (int width : {1200, 960}) {
        window.resize(width, 760);
        QCoreApplication::processEvents();
        const QPoint center = search->mapTo(&window, search->rect().center());
        QVERIFY(qAbs(center.x() - window.rect().center().x()) <= 1);
        QVERIFY(center.y() > window.height() - 50);
    }
    search->setText("DOCS");
    QCOMPARE(window.findChild<QLabel *>("detailName")->text(), QString("开发文档"));
    window.findChild<QPushButton *>("directoryFilter")->click();
    QVERIFY(!open->isEnabled());
    search->clear();
    QVERIFY(open->isEnabled());
    window.findChild<QPushButton *>("openAll")->click();
    QCOMPARE(calls, 2);
}

QTEST_MAIN(MainWindowTest)
#include "test_mainwindow.moc"
