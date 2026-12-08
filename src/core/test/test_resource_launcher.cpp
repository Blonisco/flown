#include "core/launch/resource_launcher.h"

#include <QTemporaryDir>
#include <QFile>
#include <QtTest>

using flown::launch::ResourceLauncher;
using flown::model::Resource;

class ResourceLauncherTest : public QObject {
    Q_OBJECT
private slots:
    void opensWebUrl();
    void opensDirectory();
    void opensFile();
    void rejectsInvalidResources();
    void reportsOpenFailure();
};

void ResourceLauncherTest::opensWebUrl()
{
    QUrl opened;
    ResourceLauncher launcher([&](const QUrl &url) { opened = url; return true; });
    const QUrl web(QStringLiteral("https://example.com/a%20b?q=hello%20world"));
    QCOMPARE(launcher.launch({QUuid::createUuid(), Resource::Type::Url, web, {}}),
             ResourceLauncher::Result::OpenRequestAccepted);
    QCOMPARE(opened, web);
}

void ResourceLauncherTest::opensDirectory()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QUrl opened;
    ResourceLauncher launcher([&](const QUrl &url) { opened = url; return true; });
    const QUrl folder = QUrl::fromLocalFile(dir.path());
    QCOMPARE(launcher.launch({QUuid::createUuid(), Resource::Type::Directory, folder, {}}),
             ResourceLauncher::Result::OpenRequestAccepted);
    QCOMPARE(opened, folder);
}

void ResourceLauncherTest::opensFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("document.txt");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    QUrl opened;
    ResourceLauncher launcher([&](const QUrl &url) { opened = url; return true; });
    const QUrl url = QUrl::fromLocalFile(path);
    QCOMPARE(launcher.launch({QUuid::createUuid(), Resource::Type::File, url, {}}),
             ResourceLauncher::Result::OpenRequestAccepted);
    QCOMPARE(opened, url);
}

void ResourceLauncherTest::rejectsInvalidResources()
{
    int calls = 0;
    ResourceLauncher launcher([&](const QUrl &) { ++calls; return true; });
    QTemporaryDir dir;
    QCOMPARE(launcher.launch({{}, Resource::Type::Url, QUrl("ftp://example.com"), {}}),
             ResourceLauncher::Result::InvalidLocation);
    QCOMPARE(launcher.launch({{}, Resource::Type::Url, QUrl("https:///missing-host"), {}}),
             ResourceLauncher::Result::InvalidLocation);
    QCOMPARE(launcher.launch({{}, Resource::Type::Directory, QUrl("https://example.com"), {}}),
             ResourceLauncher::Result::InvalidLocation);
    QCOMPARE(launcher.launch({{}, Resource::Type::Directory,
                              QUrl::fromLocalFile(dir.filePath("missing")), {}}),
             ResourceLauncher::Result::MissingDirectory);
    QCOMPARE(launcher.launch({{}, Resource::Type::File,
                              QUrl::fromLocalFile(dir.path()), {}}),
             ResourceLauncher::Result::MissingFile);
    QCOMPARE(launcher.launch({{}, Resource::Type::File,
                              QUrl::fromLocalFile(dir.filePath("missing.txt")), {}}),
             ResourceLauncher::Result::MissingFile);
    QCOMPARE(launcher.launch({{}, Resource::Type::File,
                              QUrl("https://example.com"), {}}),
             ResourceLauncher::Result::InvalidLocation);
    QCOMPARE(calls, 0);
}

void ResourceLauncherTest::reportsOpenFailure()
{
    ResourceLauncher launcher([](const QUrl &) { return false; });
    QCOMPARE(launcher.launch({{}, Resource::Type::Url, QUrl("https://example.com"), {}}),
             ResourceLauncher::Result::OpenFailed);
}

QTEST_GUILESS_MAIN(ResourceLauncherTest)
#include "test_resource_launcher.moc"
