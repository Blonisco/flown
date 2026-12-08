#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include "core/launch/resource_launcher.h"
#include "core/storage/resource_store.h"

#include <memory>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr, QString databasePath = {},
                        flown::launch::ResourceLauncher::OpenUrl openUrl = {});
    ~MainWindow() override;

private:
    Ui::MainWindow *ui;
    std::unique_ptr<flown::storage::ResourceStore> store_;
    flown::launch::ResourceLauncher launcher_;
    void reloadContexts(const QUuid &selected);
    void createContext();
    void addResource();
    void filterResources();
    void showDetails();
    void openAll();
    void showResources(const QUuid &contextId);
    bool openResource(const QUuid &resourceId);
};
#endif // MAINWINDOW_H
