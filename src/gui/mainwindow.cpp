#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QPainter>
#include <QPalette>
#include <QAction>
#include <QFileDialog>
#include <QHeaderView>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QShortcut>
#include <QButtonGroup>
#include <QStyle>
#include <QDir>
#include <QListWidgetItem>
#include <QStandardPaths>
#include <QTreeWidgetItem>

#include <utility>

namespace {
QString resourceType(flown::model::Resource::Type type)
{
    using Type = flown::model::Resource::Type;
    switch (type) {
    case Type::File: return QObject::tr("文件");
    case Type::Directory: return QObject::tr("目录");
    case Type::Url: return QObject::tr("网页");
    }
    return {};
}
}

MainWindow::MainWindow(QWidget *parent, QString databasePath,
                       flown::launch::ResourceLauncher::OpenUrl openUrl)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , launcher_(std::move(openUrl))
{
    // Match the backing-store background to the light workspace, including
    // pixels exposed between child widgets at fractional display scales.
    QPalette colors = palette();
    colors.setColor(QPalette::Window, Qt::white);
    colors.setColor(QPalette::Base, Qt::white);
    colors.setColor(QPalette::Button, Qt::white);
    colors.setColor(QPalette::WindowText, QColor("#20232a"));
    colors.setColor(QPalette::Text, QColor("#20232a"));
    colors.setColor(QPalette::ButtonText, QColor("#20232a"));
    colors.setColor(QPalette::PlaceholderText, QColor("#646974"));
    setPalette(colors);
    setAutoFillBackground(true);
    ui->setupUi(this);
    ui->contentSplitter->setSizes({232, 967});
    ui->contentSplitter->setStretchFactor(1, 1);
    ui->detailSplitter->setSizes({682, 284});
    ui->detailSplitter->setStretchFactor(0, 1);
    ui->resourceList->setColumnWidth(0, 204);
    ui->resourceList->setColumnWidth(1, 76);
    ui->resourceList->header()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    auto *filters = new QButtonGroup(ui->filters);
    filters->addButton(ui->allFilter, 0);
    filters->addButton(ui->directoryFilter, 1);
    filters->addButton(ui->fileFilter, 2);
    filters->addButton(ui->urlFilter, 3);
    connect(filters, &QButtonGroup::idClicked, this, &MainWindow::filterResources);
    ui->resourceLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    ui->feedback->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    for (auto *label : {ui->detailName, ui->location, ui->memberships})
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    ui->statusbar->hide();
    connect(ui->statusbar, &QStatusBar::messageChanged, this, [this](const QString &message) {
        const QString hint = message.isEmpty() ? tr("双击资源以打开") : message;
        ui->feedback->setToolTip(hint);
        ui->feedback->setText(ui->feedback->fontMetrics().elidedText(hint, Qt::ElideRight,
                                                                   ui->feedback->width()));
    });
    ui->centralwidget->setEnabled(false);
    ui->resourceList->setSelectionMode(QAbstractItemView::SingleSelection);

    if (databasePath.isEmpty()) {
        const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (!QDir().mkpath(dataDir)) {
            ui->statusbar->showMessage(tr("无法创建数据目录：%1").arg(dataDir));
            return;
        }
        databasePath = dataDir + QStringLiteral("/flown.sqlite");
    }
    store_ = std::make_unique<flown::storage::ResourceStore>(databasePath);
    if (!store_->isOpen()) {
        ui->statusbar->showMessage(tr("无法打开资源库：%1").arg(store_->lastError()));
        return;
    }

    ui->centralwidget->setEnabled(true);
    QPixmap magnifier(32, 32);
    magnifier.fill(Qt::transparent);
    {
        QPainter painter(&magnifier);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor("#464f60"), 2.5, Qt::SolidLine, Qt::RoundCap));
        painter.drawEllipse(QRectF(4, 4, 17, 17));
        painter.drawLine(19, 19, 28, 28);
    }
    ui->search->addAction(QIcon(magnifier), QLineEdit::LeadingPosition);
    auto *shortcut = new QShortcut(QKeySequence("Ctrl+K"), this);
    ui->search->setPlaceholderText(tr("搜索当前情景的资源"));
    auto *keyHint = new QLabel(shortcut->key().toString(QKeySequence::NativeText), ui->search);
    keyHint->setStyleSheet("color: #646974; font-size: 12px;");
    keyHint->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto *searchLayout = new QHBoxLayout(ui->search);
    searchLayout->setContentsMargins(0, 0, 16, 0);
    searchLayout->addWidget(keyHint, 0, Qt::AlignRight);
    connect(ui->search, &QLineEdit::textChanged, keyHint, [keyHint](const QString &text) {
        keyHint->setVisible(text.isEmpty());
    });
    connect(shortcut, &QShortcut::activated, this, [this] {
        ui->search->setFocus();
        ui->search->selectAll();
    });
    connect(ui->search, &QLineEdit::textChanged, this, &MainWindow::filterResources);
    connect(ui->plus, &QPushButton::clicked, this, &MainWindow::createContext);
    connect(ui->newContext, &QPushButton::clicked, this, &MainWindow::createContext);
    connect(ui->addResource, &QPushButton::clicked, this, &MainWindow::addResource);
    connect(ui->openAll, &QPushButton::clicked, this, &MainWindow::openAll);
    connect(ui->contextList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *item) {
                if (item) showResources(item->data(Qt::UserRole).toUuid());
            });
    connect(ui->resourceList, &QTreeWidget::currentItemChanged, this, &MainWindow::showDetails);
    connect(ui->resourceList, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) {
        openResource(item->data(0, Qt::UserRole).toUuid());
    });
    connect(ui->openSelected, &QPushButton::clicked, this, [this] {
        if (auto *item = ui->resourceList->currentItem())
            openResource(item->data(0, Qt::UserRole).toUuid());
    });
    auto *settings = new QMenu(this);
    auto *details = settings->addAction(tr("显示资源详情"));
    details->setCheckable(true);
    details->setChecked(true);
    connect(details, &QAction::toggled, ui->details, &QWidget::setVisible);
    ui->settings->setMenu(settings);
    ui->settings->setIcon(QIcon::fromTheme("preferences-system"));
    reloadContexts({});
}

void MainWindow::reloadContexts(const QUuid &selected)
{
    ui->contextList->clear();
    int row = 0;
    for (const auto &context : store_->contexts()) {
        auto *item = new QListWidgetItem(context.name(), ui->contextList);
        item->setData(Qt::UserRole, context.id());
        item->setToolTip(context.description());
        item->setIcon(QIcon::fromTheme("folder", style()->standardIcon(QStyle::SP_DirIcon)));
        auto *count = new QLabel(QString::number(context.resourceIds().size()));
        count->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        count->setMargin(10);
        count->setAttribute(Qt::WA_TransparentForMouseEvents);
        ui->contextList->setItemWidget(item, count);
        if (context.id() == selected) row = ui->contextList->row(item);
    }
    ui->addResource->setEnabled(ui->contextList->count() > 0);
    if (ui->contextList->count()) ui->contextList->setCurrentRow(row);
    else filterResources();
}

void MainWindow::createContext()
{
    const QString name = QInputDialog::getText(this, tr("新建情景"), tr("情景名称")).trimmed();
    if (name.isEmpty()) return;
    const auto id = QUuid::createUuid();
    if (!store_->saveContext(flown::model::Context(id, name))) {
        QMessageBox::warning(this, tr("无法保存情景"), store_->lastError());
        return;
    }
    reloadContexts(id);
}

void MainWindow::addResource()
{
    using Type = flown::model::Resource::Type;
    auto *current = ui->contextList->currentItem();
    if (!current) return;
    const auto id = current->data(Qt::UserRole).toUuid();
    const QStringList choices{tr("文件"), tr("目录"), tr("网页")};
    const QString choice = QInputDialog::getItem(this, tr("添加资源"), tr("资源类型"),
                                                choices, 0, false);
    if (choice.isEmpty()) return;
    const auto type = static_cast<Type>(choices.indexOf(choice));
    QUrl url;
    if (type == Type::Url) {
        const QString address = QInputDialog::getText(this, tr("添加网页"), tr("网页地址")).trimmed();
        if (address.isEmpty()) return;
        url = QUrl::fromUserInput(address);
        if (!url.isValid() || url.host().isEmpty() ||
            (url.scheme() != "http" && url.scheme() != "https")) {
            QMessageBox::warning(this, tr("无法添加"), tr("请输入有效的 HTTP 或 HTTPS 地址"));
            return;
        }
    } else {
        const QString path = type == Type::Directory ? QFileDialog::getExistingDirectory(this)
                                                    : QFileDialog::getOpenFileName(this);
        if (path.isEmpty()) return;
        url = QUrl::fromLocalFile(path);
    }
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("添加资源"), tr("显示名称（可选）"),
        QLineEdit::Normal, url.isLocalFile() ? url.fileName() : url.host(), &ok);
    if (!ok) return;
    if (!store_->saveResourceInContext(id, {QUuid::createUuid(), type, url, name.trimmed()})) {
        QMessageBox::warning(this, tr("无法添加资源"), store_->lastError());
        return;
    }
    ui->search->clear();
    ui->allFilter->setChecked(true);
    reloadContexts(id);
    auto *list = ui->resourceList;
    list->setCurrentItem(list->topLevelItem(list->topLevelItemCount() - 1));
}

void MainWindow::showResources(const QUuid &contextId)
{
    using Type = flown::model::Resource::Type;
    ui->resourceList->clear();
    ui->resourceLabel->setText(ui->contextList->currentItem()->text());
    for (const auto &resource : store_->resourcesInContext(contextId)) {
        const QString location = resource.location.isLocalFile()
            ? resource.location.toLocalFile() : resource.location.toDisplayString();
        const QString name = resource.displayName.isEmpty() ? location : resource.displayName;
        auto *item = new QTreeWidgetItem(ui->resourceList, {name, resourceType(resource.type), location});
        item->setData(0, Qt::UserRole, resource.id);
        int category = 3;
        if (resource.type == Type::Directory) category = 1;
        if (resource.type == Type::File) category = 2;
        item->setData(1, Qt::UserRole, category);
        item->setToolTip(0, name);
        item->setToolTip(2, location);
        QIcon icon = style()->standardIcon(QStyle::SP_FileIcon);
        if (resource.type == Type::Directory) icon = style()->standardIcon(QStyle::SP_DirIcon);
        if (resource.type == Type::Url) icon = QIcon::fromTheme("web-browser", icon);
        item->setIcon(0, icon);
    }
    ui->statusbar->clearMessage();
    filterResources();
}

void MainWindow::filterResources()
{
    const QString query = ui->search->text().trimmed();
    const QStringList labels{tr("全部"), tr("目录"), tr("文件"), tr("网页")};
    auto *filters = ui->allFilter->group();
    const int tab = filters->checkedId();
    int counts[4] = {};
    QTreeWidgetItem *first = nullptr;
    auto *list = ui->resourceList;
    for (int i = 0; i < list->topLevelItemCount(); ++i) {
        auto *item = list->topLevelItem(i);
        const bool match = item->text(0).contains(query, Qt::CaseInsensitive)
                        || item->text(2).contains(query, Qt::CaseInsensitive);
        const int category = item->data(1, Qt::UserRole).toInt();
        if (match) {
            ++counts[0];
            ++counts[category];
        }
        item->setHidden(!match || (tab != 0 && tab != category));
        if (!first && !item->isHidden()) first = item;
    }
    for (int i = 0; i < labels.size(); ++i)
        filters->button(i)->setText(tr("%1  %2").arg(labels[i]).arg(counts[i]));
    ui->count->setText(tr("%1 个资源").arg(counts[tab]));
    ui->openAll->setEnabled(list->topLevelItemCount() > 0);
    ui->openAll->setToolTip(tr("打开当前情景的全部 %1 个资源（包括筛选隐藏的资源）")
                            .arg(list->topLevelItemCount()));
    ui->emptyHint->setVisible(!first);
    if (!ui->contextList->currentItem()) ui->emptyHint->setText(tr("新建情景后即可添加资源"));
    else ui->emptyHint->setText(list->topLevelItemCount() ? tr("没有匹配的资源") : tr("点击「添加资源」开始"));
    if (!list->currentItem() || list->currentItem()->isHidden()) list->setCurrentItem(first);
    showDetails();
}

void MainWindow::showDetails()
{
    auto *item = ui->resourceList->currentItem();
    ui->openSelected->setEnabled(item);
    ui->locationCaption->setVisible(item);
    ui->contextCaption->setVisible(item);
    ui->preview->setPixmap(item ? item->icon(0).pixmap(76) : QPixmap());
    ui->detailName->setText(item ? item->text(0) : tr("选择资源"));
    ui->detailType->setText(item ? item->text(1) : QString());
    ui->location->setText(item ? item->text(2) : QString());
    ui->openSelected->setText(item ? tr("打开%1").arg(item->text(1)) : tr("打开资源"));
    ui->memberships->setText(item ? store_->contextNamesForResource(item->data(0, Qt::UserRole).toUuid())
                                    .join(QStringLiteral("、")) : QString());
}

void MainWindow::openAll()
{
    int accepted = 0;
    QStringList failures;
    for (int i = 0; i < ui->resourceList->topLevelItemCount(); ++i) {
        auto *item = ui->resourceList->topLevelItem(i);
        if (openResource(item->data(0, Qt::UserRole).toUuid()))
            ++accepted;
        else
            failures.append(item->text(0) + QStringLiteral(" — ") + ui->statusbar->currentMessage());
    }
    ui->statusbar->showMessage(tr("已请求打开 %1 个，失败 %2 个").arg(accepted).arg(failures.size()));
    if (!failures.isEmpty()) QMessageBox::warning(this, tr("部分资源无法打开"), failures.join(QChar::LineFeed));
}

bool MainWindow::openResource(const QUuid &resourceId)
{
    if (!store_ || resourceId.isNull()) return false;
    const auto resource = store_->resource(resourceId);
    if (!resource) {
        ui->statusbar->showMessage(tr("连接已不存在或读取失败"));
        return false;
    }
    using Result = flown::launch::ResourceLauncher::Result;
    switch (launcher_.launch(*resource)) {
    case Result::OpenRequestAccepted:
        ui->statusbar->showMessage(tr("已请求打开：%1").arg(
            resource->displayName.isEmpty() ? resource->location.toDisplayString()
                                            : resource->displayName), 3000);
        return true;
    case Result::InvalidLocation:
        ui->statusbar->showMessage(tr("连接地址无效"));
        break;
    case Result::MissingFile:
        ui->statusbar->showMessage(tr("文件不存在"));
        break;
    case Result::MissingDirectory:
        ui->statusbar->showMessage(tr("目录不存在"));
        break;
    case Result::UnsupportedType:
        ui->statusbar->showMessage(tr("不支持此连接类型"));
        break;
    case Result::OpenFailed:
        ui->statusbar->showMessage(tr("无法打开连接"));
        break;
    }
    return false;
}

MainWindow::~MainWindow()
{
    delete ui;
}
