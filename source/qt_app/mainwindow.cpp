#include "mainwindow.h"
#include <QUdpSocket>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QFileDialog>
#include <QProgressBar>
#include <QDesktopServices>
#include <QVersionNumber>
#include <QProcess>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <wlanapi.h>
#endif
#include "pcrenderer.h"
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDateTime>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSpinBox>
#include <QSlider>
#include <QHBoxLayout>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QTimer>
#include <QCloseEvent>
#include <QJsonDocument>
#include <QDialog>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QStandardItemModel>
#include <QGridLayout>
#include "geometry.h"
#include "infotext.h"
#include "digitfont.h"
#include "gradient.h"
#include "arteditor.h"
#include "timezones.h"
#include <QJsonArray>
#include <QSignalBlocker>
#include "feededitor.h"
#include "apsecuritydialog.h"
#include <QScopedValueRollback>
#include "apptheme.h"
#include <QFrame>
#include <QTabWidget>
#include <QTabBar>
#include <QToolButton>
#include <QResizeEvent>
#include <QStyle>

namespace {
bool joinSetupNetwork() {
#ifdef Q_OS_WIN
    HANDLE client = nullptr;
    DWORD negotiated = 0;
    if (WlanOpenHandle(2, nullptr, &negotiated, &client) != ERROR_SUCCESS) return false;
    WLAN_INTERFACE_INFO_LIST *interfaces = nullptr;
    bool started = false;
    if (WlanEnumInterfaces(client, nullptr, &interfaces) == ERROR_SUCCESS) {
        DOT11_SSID target{};
        target.uSSIDLength = 9;
        memcpy(target.ucSSID, "BallClock", target.uSSIDLength);
        for (DWORD i=0; i<interfaces->dwNumberOfItems && !started; ++i) {
            const GUID &adapter = interfaces->InterfaceInfo[i].InterfaceGuid;
            WLAN_AVAILABLE_NETWORK_LIST *networks = nullptr;
            if (WlanGetAvailableNetworkList(client, &adapter, 0, nullptr, &networks) != ERROR_SUCCESS)
                continue;
            for (DWORD j=0; j<networks->dwNumberOfItems; ++j) {
                const auto &network = networks->Network[j];
                if (network.dot11Ssid.uSSIDLength != target.uSSIDLength ||
                    memcmp(network.dot11Ssid.ucSSID, target.ucSSID, target.uSSIDLength)) continue;
                WLAN_CONNECTION_PARAMETERS params{};
                params.dot11BssType = dot11_BSS_type_infrastructure;
                if (network.strProfileName[0]) {
                    params.wlanConnectionMode = wlan_connection_mode_profile;
                    params.strProfile = network.strProfileName;
                } else if (!network.bSecurityEnabled) {
                    params.wlanConnectionMode = wlan_connection_mode_discovery_unsecure;
                    params.pDot11Ssid = &target;
                } else continue;
                started = WlanConnect(client, &adapter, &params, nullptr) == ERROR_SUCCESS;
                if (started) break;
            }
            WlanFreeMemory(networks);
        }
        WlanFreeMemory(interfaces);
    }
    WlanCloseHandle(client, nullptr);
    return started;
#else
    return false;
#endif
}

QSettings profileStore() {
    const QString testFile=qEnvironmentVariable("BALLCLOCK_PROFILE_FILE");
    if(!testFile.isEmpty()) return QSettings(testFile,QSettings::IniFormat);
    return QSettings("BallClock","ControllerUSBv3");
}
QString valueText(const QJsonValue &v) {
    return v.isString() ? v.toString() : QString::number(v.toInt());
}
struct Field { const char *key; const char *label; char type; int lo = 0; int hi = 255; QStringList options; };
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), m_usb(new UsbClock(this)),m_wifi(new WifiClock(this)),m_clock(m_usb) {
    applyBallClockTheme();setWindowTitle("BallClock 3.1u — управление часами");resize(1120,860);setMinimumSize(680,600);
    auto *body=new QWidget;body->setObjectName("appBody");setCentralWidget(body);
    auto *layout=new QVBoxLayout(body);layout->setContentsMargins(22,18,22,16);layout->setSpacing(14);
    auto *header=new QHBoxLayout;auto *brandLayout=new QVBoxLayout;brandLayout->setSpacing(2);
    auto *brand=new QLabel("BallClock");brand->setObjectName("brand");brandLayout->addWidget(brand);
    auto *brandHint=new QLabel("Управление часами · USB и Wi-Fi");brandHint->setObjectName("brandHint");brandLayout->addWidget(brandHint);header->addLayout(brandLayout,1);
    m_connectionBadge=new QLabel("Не подключено");m_connectionBadge->setObjectName("connectionBadge");m_connectionBadge->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Fixed);header->addWidget(m_connectionBadge);layout->addLayout(header);
    m_workspaceLayout=new QBoxLayout(QBoxLayout::LeftToRight);m_workspaceLayout->setSpacing(20);layout->addLayout(m_workspaceLayout,1);
    m_sidebarScroll=new QScrollArea;m_sidebarScroll->setObjectName("previewSidebar");m_sidebarScroll->setWidgetResizable(true);m_sidebarScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *sidebar=new QWidget;m_sidebarScroll->setWidget(sidebar);m_sidebarLayout=new QBoxLayout(QBoxLayout::TopToBottom,sidebar);m_sidebarLayout->setContentsMargins(0,0,0,0);m_sidebarLayout->setSpacing(14);
    auto card=[](const char *name){auto *frame=new QFrame;frame->setObjectName(name);frame->setProperty("role","card");return frame;};
    auto *preview=card("previewCard");auto *previewLayout=new QVBoxLayout(preview);previewLayout->setContentsMargins(16,16,16,16);previewLayout->setSpacing(10);
    auto *previewTitle=new QLabel("ПРЕДПРОСМОТР");previewTitle->setProperty("role","eyebrow");previewLayout->addWidget(previewTitle);
    m_display=new LedMatrixWidget;m_display->setObjectName("clockPreview");m_display->setMinimumHeight(135);m_display->setMaximumHeight(220);previewLayout->addWidget(m_display,1);
    auto *rgbHint=new QLabel("128 шариков · реальные цвета RGB");rgbHint->setProperty("role","hint");previewLayout->addWidget(rgbHint);
    m_info=new QLabel("Подключите часы, чтобы увидеть их состояние.");m_info->setObjectName("deviceInfo");m_info->setProperty("role","hint");m_info->setTextFormat(Qt::PlainText);m_info->setWordWrap(true);previewLayout->addWidget(m_info);m_sidebarLayout->addWidget(preview);
    auto *connection=card("connectionCard");auto *connectionLayout=new QVBoxLayout(connection);connectionLayout->setContentsMargins(16,16,16,16);connectionLayout->setSpacing(10);
    auto *connectionTitle=new QLabel("ПОДКЛЮЧЕНИЕ");connectionTitle->setProperty("role","eyebrow");auto *connectionHeading=new QHBoxLayout;connectionHeading->addWidget(connectionTitle,1);
    auto *query=new QToolButton;query->setObjectName("queryState");query->setText("Обновить");query->setToolTip("Прочитать состояние часов");connectionHeading->addWidget(query);connectionLayout->addLayout(connectionHeading);
    auto *row = new QHBoxLayout;row->setSpacing(8);
    m_connectionMode=new QComboBox; m_connectionMode->addItems({"USB / провод","Wi-Fi / IP"}); row->addWidget(m_connectionMode);
    m_connectionMode->setAccessibleName("Способ подключения");m_connectionMode->setMinimumWidth(0);
    m_ports = new QComboBox;m_ports->setAccessibleName("USB-порт часов");m_ports->setMinimumWidth(0);row->addWidget(m_ports,1);
    m_networkAddress=new QLineEdit(profileStore().value("clockAddress","ballclock.local").toString());
    m_networkAddress->setPlaceholderText("IP или ballclock.local");m_networkAddress->setAccessibleName("IP-адрес часов"); row->addWidget(m_networkAddress,1);connectionLayout->addLayout(row);
    auto *connectionActions=new QHBoxLayout;connectionActions->setSpacing(8);
    auto *refresh = new QPushButton("Обновить порты");refresh->setVisible(false);connectionActions->addWidget(refresh);
    m_connect = new QPushButton("Подключить USB");m_connect->setObjectName("connectButton");m_connect->setProperty("primary",true);connectionActions->addWidget(m_connect,1);connectionLayout->addLayout(connectionActions);
    m_status = new QLabel("Ищем BallClock в домашней сети. Для первого подключения выберите «Настроить новые часы».");m_status->setProperty("role","hint");m_status->setTextFormat(Qt::PlainText);m_status->setWordWrap(true);connectionLayout->addWidget(m_status);
    auto *setup = new QPushButton("Настроить новые часы");
    connectionLayout->addWidget(setup);
    connect(setup, &QPushButton::clicked, this, [this] {
        if (m_clock->isReady()) {
            m_tabs->setCurrentIndex(4);
            return;
        }
        if (m_wifi->isOpen()) m_wifi->close();
        m_connectionMode->setCurrentIndex(1);
        m_autoConnect = true;
        m_networkAddress->setText("192.168.4.1");
        m_status->setText("Выберите Wi-Fi BallClock. После подключения откроется настройка сети.");
        if (joinSetupNetwork()) {
            m_status->setText("Подключаемся к сети BallClock…");
            QTimer::singleShot(12000,this,[this] {
                if (m_autoConnect && m_clock==m_wifi && !m_wifi->isReady())
                    QDesktopServices::openUrl(QUrl("ms-availablenetworks:"));
            });
        } else QDesktopServices::openUrl(QUrl("ms-availablenetworks:"));
    });
    m_sidebarLayout->addWidget(connection);m_sidebarLayout->addStretch();m_workspaceLayout->addWidget(m_sidebarScroll);
    m_controls = new QWidget;m_controls->setObjectName("settingsPanel");auto *controls = new QVBoxLayout(m_controls);controls->setContentsMargins(0,0,0,0);
    buildSettings(controls);m_workspaceLayout->addWidget(m_controls,1);
    auto *sync = new QPushButton("Синхронизировать дату и время с ПК");sync->setObjectName("syncTime");sync->setProperty("action",true);m_pageLayouts[2]->insertWidget(m_pageLayouts[2]->count()-1,sync);
    auto *joinWifi=new QPushButton("Применить режим Wi-Fi / подключить");joinWifi->setProperty("action",true);m_pageLayouts[4]->insertWidget(m_pageLayouts[4]->count()-1,joinWifi);
    joinWifi->setObjectName("applyWifiMode");
    auto *upgrade = new QPushButton("Обновление прошивки");
    m_pageLayouts[4]->insertWidget(m_pageLayouts[4]->count()-1, upgrade);
    connect(upgrade, &QPushButton::clicked, this, &MainWindow::editFirmware);
    auto *saveCard=new QFrame;saveCard->setObjectName("saveCard");auto *saveLayout=new QHBoxLayout(saveCard);saveLayout->setContentsMargins(16,12,16,12);saveLayout->setSpacing(18);
    auto *saveCopy=new QVBoxLayout;saveCopy->setSpacing(3);auto *saveTitle=new QLabel("Настройки сохраняются автоматически");saveTitle->setWordWrap(true);saveCopy->addWidget(saveTitle);
    auto *saveHint=new QLabel("После отключения приложения часы продолжат работу.");saveHint->setWordWrap(true);saveHint->setProperty("role","hint");saveCopy->addWidget(saveHint);saveLayout->addLayout(saveCopy,1);
    m_apply = new QPushButton("Все изменения сохранены");m_apply->setObjectName("saveSettings");m_apply->setProperty("primary",true);m_apply->setMinimumWidth(230);m_apply->setEnabled(false);saveLayout->addWidget(m_apply);layout->addWidget(saveCard);
    auto *showLog=new QToolButton;showLog->setObjectName("showLog");showLog->setText("Показать журнал подключения");showLog->setCheckable(true);layout->addWidget(showLog,0,Qt::AlignLeft);
    m_log = new QTextEdit;m_log->setObjectName("diagnosticLog");m_log->setReadOnly(true);m_log->setMaximumHeight(130);m_log->hide();m_log->document()->setMaximumBlockCount(500);layout->addWidget(m_log);
    connect(showLog,&QToolButton::toggled,this,[this,showLog](bool visible){m_log->setVisible(visible);showLog->setText(visible?"Скрыть журнал подключения":"Показать журнал подключения");});
    updateResponsiveLayout();
    m_debounce=new QTimer(this); m_debounce->setSingleShot(true); m_debounce->setInterval(180);
    connect(m_debounce,&QTimer::timeout,this,&MainWindow::apply);
    m_desired=QJsonDocument::fromJson(profileStore().value("profile").toByteArray()).object();
    m_haveLocalProfile=!m_desired.isEmpty();
    if (m_desired.isEmpty()) m_desired=QJsonObject{{"font",1},{"color","ffffff"},{"lead",0},{"blink",1},
        {"bmode",1},{"bcolor","063c6d"},{"pal",0},{"bbright",200},{"speed",50},{"scale",50},{"angle",0},
        {"autoB",0},{"bright",100},{"bmin",10},{"bmax",255},{"adcMin",0},{"adcMax",1023},
        {"night",0},{"ncolor","ff0000"},{"nthr",50},{"gmt",180},{"ntp","pool.ntp.org"},{"showIp",1},{"ssid",""}};
    if(!m_desired.contains("apOnly")) m_desired.insert("apOnly",1);
    if(m_desired.contains("gmt")&&!timezoneValid(m_desired.value("gmt").toInt())) {
        m_desired.insert("gmt",timezoneRounded(m_desired.value("gmt").toInt()));
        persistProfile();
    }
    m_art=QJsonDocument::fromJson(profileStore().value("artNames").toByteArray()).object();
    for(int i=0;i<ART_SLOTS;++i){const QByteArray data=profileStore().value("artScene"+QString::number(i)).toByteArray();if(artDataValid(data.constData()))m_artScenes[i]=data;}
    refreshPorts();
    connect(m_connectionMode,&QComboBox::currentIndexChanged,this,[this,refresh](int index) {
        if(m_clock->isOpen()) return;
        m_clock=index==0 ? static_cast<ClockTransport *>(m_usb) : static_cast<ClockTransport *>(m_wifi);
        refresh->setVisible(index==0); refresh->setEnabled(index==0); updateConnectionUi();
    });
    m_connectionMode->setCurrentIndex(1);
    updateConnectionUi();
    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshPorts);
    connect(m_connect, &QPushButton::clicked, this, [this]() {
        m_autoConnect = !m_clock->isOpen();
        if (m_clock->isOpen()) { m_disconnectRequested=true; apply(); return; }
        const QString endpoint=m_clock==m_usb ? m_ports->currentText() : m_networkAddress->text();
        if (endpoint.trimmed().isEmpty()) { log("Не указан COM-порт или IP часов"); return; }
        if (m_clock->open(endpoint)) {
            updateConnectionUi();
            m_status->setText(m_clock==m_usb ? "Ожидание запуска платы и проверки USB..." : "Соединение с часами по Wi-Fi...");
        }
    });
    for(ClockTransport *transport:{static_cast<ClockTransport *>(m_usb),static_cast<ClockTransport *>(m_wifi)}) {
    connect(transport,&ClockTransport::message,this,[this,transport](const QString &text) { if(transport==m_clock) log(text); });
    connect(transport, &ClockTransport::failure, this, [this,transport](const QString &text) {
        if(transport!=m_clock) return;
        if(m_applying) { m_autoSaveBlocked=true; m_debounce->stop(); m_apply->setText("Ошибка сохранения — повторить"); }
        m_apPasswordApplying=false;
        log("Ошибка: " + text); m_status->setText(text); m_applying = false;
        if(m_scanSending){m_scanSending=false;m_scanStatus->setText("Не удалось запустить поиск. Повторите через несколько секунд.");}
        m_stopping=false; m_sent.clear();
        m_apply->setEnabled(m_clock->hasTelemetry() && !m_dirty.isEmpty());
        updateConnectionUi();
        if((m_disconnectRequested || m_closing) && m_dirty.isEmpty()) {
            QTimer::singleShot(0,this,[this]() { m_clock->close(); if(m_closing) close(); });
        }
    });
    connect(transport, &ClockTransport::readyChanged, this, [this,transport](bool ready) {
        if(transport!=m_clock) return;
        if (!ready) {
            m_status->setText("Соединение отключено. Часы продолжают работу с последними сохранёнными настройками.");
            m_apply->setEnabled(false); m_applying = false; m_timeSynced=false;
            m_disconnectRequested=false; m_stopping=false; m_wifiJoinRequested=false;
        } else {
            m_autoSaveBlocked=false;
            m_status->setText("Соединение установлено. Проверка режима Qt → часы...");
            QTimer::singleShot(0, this, [this]() { if (m_clock->isReady() && !m_clock->isBusy()) m_clock->send({"state"}); });
        }
        updateConnectionUi();
    });
    connect(transport,&ClockTransport::stateReceived,this,[this,transport](const QJsonObject &state) { if(transport==m_clock) adoptState(state); });
    connect(transport,&ClockTransport::frameReceived,this,[this,transport](const QByteArray &rgb){if(transport==m_clock&&(m_feedEditing||m_desired.value("netData").toInt())){m_display->setFrame(rgb);m_lastFrame.restart();}});
    connect(transport, &ClockTransport::pixelsAcknowledged, this, [this,transport](const QByteArray &) {
        if(transport!=m_clock) return;
        m_lastFrame.restart();
        m_status->setText(m_clock==m_usb ? "Qt → часы по USB: кадр показан на ленте." : "Qt → часы по Wi-Fi: кадр показан на ленте.");
    });
    connect(transport, &ClockTransport::completed, this, [this,transport]() {
        if(transport!=m_clock) return;
        m_scanSending=false;
        if(m_apPasswordApplying){m_apPasswordApplying=false;m_status->setText("Пароль точки сохранён. Переподключитесь к BallClock с новым паролем (или без пароля, если защита выключена).");log("Защита точки BallClock сохранена; значение пароля скрыто.");}
        if (m_applying) {
            m_applying = false;
            auto *password=qobject_cast<QLineEdit *>(m_fields.value("pass"));
            if(m_sent.contains("pass") && password->text()==m_sent.value("pass")) password->clear();
            for(auto it=m_sent.begin();it!=m_sent.end();++it) if(m_dirty.value(it.key())==it.value()) m_dirty.remove(it.key());
            m_sent.clear(); m_apply->setEnabled(!m_dirty.isEmpty() || !password->text().isEmpty());
            m_apply->setText(m_dirty.isEmpty() ? "Сохранено в памяти часов" : "Сохраняются новые изменения...");
            persistProfile();
        }
        if (m_stopping) {
            m_stopping=false; m_clock->close();
            if(m_closing) QTimer::singleShot(0,this,&QWidget::close);
        }
    });
    }
    connect(m_apply, &QPushButton::clicked, this, [this]() { stageWifiPassword(); apply(); });
    connect(query, &QToolButton::clicked, this, [this]() { m_clock->send({m_clock->hasTelemetry() ? "state" : "?"}); });
    connect(sync, &QPushButton::clicked, this, [this]() {
        if (!m_clock->canStream() || m_clock->isBusy()) { log("Дождитесь подключения и повторите синхронизацию."); return; }
        const auto now = QDateTime::currentDateTime();
        m_clock->send({QString("time %1 %2").arg(now.toSecsSinceEpoch()).arg(m_desired.value("gmt").toInt()), "save", "state"});
    });
    connect(joinWifi,&QPushButton::clicked,this,[this]() {
        if(!m_clock->isReady()) { log("Сначала подключитесь к часам по USB или IP."); return; }
        if(!m_desired.value("apOnly").toInt() && m_desired.value("ssid").toString().isEmpty()) { log("Введите SSID и пароль в разделе Wi-Fi."); return; }
        if (!m_desired.value("ssid").toString().isEmpty() && m_desired.value("apOnly").toInt() && !m_dirty.contains("apOnly"))
            changed("apOnly","0");
        stageWifiPassword();
        m_joining = true;
        m_wifiJoinRequested=true; apply();
        log(m_desired.value("apOnly").toInt() ? "Будет включена точка BallClock с сохранённой настройкой защиты. Подключите ПК к ней и используйте IP 192.168.4.1." : "Настройки Wi-Fi будут сохранены; затем часы подключатся к роутеру. Новый IP появится в состоянии часов.");
    });
    m_lastState.start(); m_lastFrame.start();
    m_animationClock.start();
    auto *timer = new QTimer(this); timer->setInterval(100);
    connect(timer, &QTimer::timeout, this, &MainWindow::poll); timer->start();
    auto *renderTimer=new QTimer(this); renderTimer->setInterval(33);
    connect(renderTimer,&QTimer::timeout,this,&MainWindow::renderPreview); renderTimer->start();
    adoptState(QJsonObject{{"s",m_desired},{"t",QJsonObject{}}});
    if (!qEnvironmentVariableIsSet("BALLCLOCK_PROFILE_FILE")) setupWireless();
    log("Изменения автоматически передаются на часы и сохраняются. После отключения остаются последние подтверждённые параметры.");
}

MainWindow::~MainWindow() {
    persistProfile();
    profileStore().setValue("serialPort", m_ports->currentText());
    profileStore().setValue("connectionMode",m_connectionMode->currentIndex());
    profileStore().setValue("clockAddress",m_networkAddress->text());
    m_usb->disconnect(this); m_wifi->disconnect(this); m_usb->close(); m_wifi->close();
}

void MainWindow::updateConnectionUi() {
    const bool usb=m_clock==m_usb,opened=m_clock->isOpen();
    m_ports->setVisible(usb); m_networkAddress->setVisible(!usb);
    m_ports->setEnabled(!opened); m_networkAddress->setEnabled(!opened); m_connectionMode->setEnabled(!opened);
    m_connect->setText(opened ? (usb?"Отключить USB":"Отключить Wi-Fi") : (usb?"Подключить USB":"Подключить Wi-Fi"));
    if(m_connectionBadge){const bool ready=m_clock->isReady();m_connectionBadge->setText(ready?(usb?"●  USB подключён":"●  Wi-Fi подключён"):opened?"Подключение…":"○  Не подключено");m_connectionBadge->setProperty("online",ready);m_connectionBadge->style()->unpolish(m_connectionBadge);m_connectionBadge->style()->polish(m_connectionBadge);}
}

void MainWindow::resizeEvent(QResizeEvent *event){QMainWindow::resizeEvent(event);updateResponsiveLayout();}

void MainWindow::updateResponsiveLayout(){
    if(!m_workspaceLayout||!m_sidebarLayout||!m_sidebarScroll)return;
    const bool compact=width()<1020;
    m_workspaceLayout->setDirection(compact?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
    m_sidebarLayout->setDirection(compact?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom);
    m_sidebarLayout->setStretch(0,compact?1:0);m_sidebarLayout->setStretch(1,compact?1:0);m_sidebarLayout->setStretch(2,compact?0:1);
    m_sidebarScroll->setMinimumWidth(compact?0:300);m_sidebarScroll->setMaximumWidth(compact?QWIDGETSIZE_MAX:340);
    m_sidebarScroll->setMinimumHeight(compact?225:0);m_sidebarScroll->setMaximumHeight(compact?250:QWIDGETSIZE_MAX);
    if(m_info)m_info->setVisible(!compact);
}

void MainWindow::stageWifiPassword() {
    const QString password=qobject_cast<QLineEdit *>(m_fields.value("pass"))->text();
    if(!password.isEmpty()) changed("pass",password);
}

void MainWindow::refreshPorts() {
    if (m_clock->isOpen()) return;
    QString previous = m_ports->currentText();
    if (previous.isEmpty()) previous = profileStore().value("serialPort").toString();
    m_ports->clear(); m_ports->addItems(UsbClock::ports());
    const int index = m_ports->findText(previous); if (index >= 0) m_ports->setCurrentIndex(index);
}

void MainWindow::log(const QString &text) {
    m_log->append(QTime::currentTime().toString("HH:mm:ss ") + text.toHtmlEscaped());
}

void MainWindow::buildSettings(QVBoxLayout *layout) {
    m_tabs=new QTabWidget;m_tabs->setObjectName("settingsTabs");m_tabs->setDocumentMode(true);m_tabs->setUsesScrollButtons(false);m_tabs->tabBar()->setExpanding(true);m_tabs->tabBar()->setDrawBase(false);layout->addWidget(m_tabs);
    const QStringList tabs={"Циферблат","Свет","Время","Рисование","Сеть","Интернет"};
    const QStringList titles={"Внешний вид","Свет и яркость","Всегда вовремя","Рисование","Подключение к сети","Автономные экраны"};
    const QStringList hints={"Шрифты, палитры и движение","Комфортное свечение днём и ночью","Время идёт в часах, а не в приложении","128 шариков — свой цвет и поведение каждого","Сети 2,4 ГГц, пароль и режим подключения","Погода, солнце и курсы — без открытого приложения"};
    for(int i=0;i<6;++i){auto *scroll=new QScrollArea;scroll->setObjectName("settingsScroll"+QString::number(i));scroll->setWidgetResizable(true);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *page=new QWidget;page->setObjectName("settingsPage");page->setProperty("section",tabs[i]);scroll->setWidget(page);auto *pageLayout=new QVBoxLayout(page);pageLayout->setContentsMargins(2,20,8,8);pageLayout->setSpacing(14);m_pageLayouts[i]=pageLayout;
        auto *title=new QLabel(titles[i]);title->setProperty("role","pageTitle");pageLayout->addWidget(title);auto *hint=new QLabel(hints[i]);hint->setWordWrap(true);hint->setProperty("role","hint");pageLayout->addWidget(hint);m_tabs->addTab(scroll,tabs[i]);
    }
    const QList<QPair<QString, QList<Field>>> groups = {
        {"Часы", {{"font","Шрифт",'e',0,3,{"Нет","Диагональный","Прямой 4×5","Свой"}},
                    {"color","Цвет",'c'}, {"blink","Мигание двоеточия",'b'}, {"lead","Ведущий ноль",'b'}}},
        {"Фон", {{"bmode","Режим",'e',0,4,{"Без фона","Градиент","Перлин","Однотонный","Рисование"}},
                 {"bcolor","Цвет фона",'c'},
                 {"pal","Палитра",'e',0,8,{"Закат","Океан","Лес","Неон","Радуга","Вечеринка","Лава","Тепло","Облака"}},
                 {"bbright","Яркость фона",'n'}, {"speed","Скорость",'n',0,100},
                  {"scale","Масштаб",'n',0,100}, {"angle","Угол",'n',-180,180}}},
        {"Рисование", {{"drawSlot","Картина",'e',0,7,{"Картина 1","Картина 2","Картина 3","Картина 4","Картина 5","Картина 6","Картина 7","Картина 8"}},{"drawDigits","Время поверх рисунка",'b'}}},
        {"Яркость", {{"autoB","Автояркость",'b'}, {"bright","Ручная яркость",'n'},
                      {"bmin","Мин. яркость",'n'}, {"bmax","Макс. яркость",'n'},
                      {"adcMin","Мин. сигнал датчика",'n',0,1023}, {"adcMax","Макс. сигнал датчика",'n',0,1023}}},
        {"Ночной режим (по датчику)", {{"night","Включён",'b'}, {"ncolor","Ночной цвет",'c'}, {"nthr","Порог",'n',0,1023}}},
        {"Время", {{"gmt","Часовой пояс UTC",'z',-720,840}, {"ntp","NTP-сервер",'t',0,39}}},
        {"Wi-Fi", {{"apOnly","Точка доступа BallClock (без роутера)",'b'}, {"showIp","Показывать IP при подключении",'b'}, {"ssid","Сеть роутера (2,4 ГГц)",'s',0,32},
                    {"pass","Пароль выбранной сети",'p',0,64}}}
    };
    for (const auto &group : groups) {
        const int page=group.first=="Часы"||group.first=="Фон"?0:group.first=="Яркость"||group.first.startsWith("Ночной")?1:group.first=="Время"?2:group.first=="Рисование"?3:4;
        auto *box = new QGroupBox(group.first.toUpper());box->setObjectName("settingsCard");auto *form = new QFormLayout(box);form->setContentsMargins(2,4,2,2);form->setVerticalSpacing(13);form->setHorizontalSpacing(16);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);form->setRowWrapPolicy(QFormLayout::WrapLongRows);m_pageLayouts[page]->addWidget(box);
        for (const auto &f : group.second) {
            const QString key = f.key; QWidget *w = nullptr,*rowWidget=nullptr;
            if(f.type=='s') {
                auto *c=new QComboBox;c->setEditable(true);c->setInsertPolicy(QComboBox::NoInsert);c->setObjectName("wifiNetworks");c->setMinimumContentsLength(18);c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);c->lineEdit()->setMaxLength(32);c->lineEdit()->setPlaceholderText("Выберите сеть или введите скрытую");w=c;
                connect(c,&QComboBox::textActivated,this,[this,key](const QString &text){changed(key,text);});
                connect(c->lineEdit(),&QLineEdit::textEdited,this,[this,key](const QString &text){changed(key,text);});
            } else if(f.type=='z') {
                auto *c=new QComboBox;w=c;c->setObjectName("timezoneOffset");c->setMaxVisibleItems(15);
                for(int minutes=-720;minutes<=840;minutes+=15){const int absolute=qAbs(minutes);c->addItem(QString("UTC%1%2:%3").arg(minutes<0?"-":"+").arg(absolute/60,2,10,QChar('0')).arg(absolute%60,2,10,QChar('0')),minutes);}
                connect(c,&QComboBox::currentIndexChanged,this,[this,c](int){changed("gmt",QString::number(c->currentData().toInt()));});
            } else if (f.type == 'b') {
                auto *c = new ToggleSwitch;c->setAccessibleName(QString::fromUtf8(f.label));w = c;
                rowWidget=new QWidget;auto *row=new QHBoxLayout(rowWidget);row->setContentsMargins(0,0,0,0);row->addStretch();row->addWidget(c);
                connect(c, &QCheckBox::toggled, this, [this,key](bool v) { changed(key, v ? "1" : "0"); });
            } else if (f.type == 'e') {
                auto *c = new QComboBox; c->addItems(f.options); w = c;
                connect(c, &QComboBox::currentIndexChanged, this, [this,key](int v) { changed(key, QString::number(v)); });
            } else if (f.type == 'n') {
                auto *c = new QSpinBox; c->setRange(f.lo,f.hi); w = c;
                auto *slider=new QSlider(Qt::Horizontal); slider->setRange(f.lo,f.hi);
                slider->setObjectName(key+"Slider");
                rowWidget=new QWidget; auto *row=new QHBoxLayout(rowWidget); row->setContentsMargins(0,0,0,0);
                row->addWidget(slider,1); row->addWidget(c); c->setMaximumWidth(90);
                connect(slider,&QSlider::valueChanged,c,&QSpinBox::setValue);
                connect(c,&QSpinBox::valueChanged,slider,&QSlider::setValue);
                connect(c, &QSpinBox::valueChanged, this, [this,key](int v) { changed(key, QString::number(v)); });
            } else if (f.type == 'c') {
                auto *c = new QPushButton("Выбрать"); w = c;
                c->setFixedWidth(120);rowWidget=new QWidget;auto *row=new QHBoxLayout(rowWidget);row->setContentsMargins(0,0,0,0);row->addStretch();row->addWidget(c);
                connect(c, &QPushButton::clicked, this, [this,key,c]() {
                    const QColor color = QColorDialog::getColor(QColor("#" + c->property("rgb").toString()),this,"Выбрать цвет",QColorDialog::DontUseNativeDialog);
                    if (!color.isValid()) return;
                    const QString rgb = color.name().mid(1); c->setProperty("rgb",rgb); c->setText(color.name());
                    c->setStyleSheet(colorChipStyle(color)); changed(key,rgb);
                });
            } else {
                auto *c = new QLineEdit; c->setMaxLength(f.hi); w = c;
                if (f.type == 'p') c->setEchoMode(QLineEdit::Password);
                connect(c, &QLineEdit::textEdited, this, [this,key](const QString &v) {
                    if(key=="pass") {
                        // Password is a draft until an explicit click, never a per-character setting.
                        m_dirty.remove("pass");
                        m_apply->setEnabled(m_clock->canStream() && (!m_dirty.isEmpty() || !v.isEmpty()));
                        m_apply->setText("Сохранить настройки и пароль");
                        return;
                    }
                    changed(key,v);
                });
            }
            w->setAccessibleName(QString::fromUtf8(f.label));m_fields[key] = w;
            auto *label=new QLabel(QString::fromUtf8(f.label));label->setWordWrap(true);label->setBuddy(w);form->addRow(label,rowWidget?rowWidget:w);
        }
        if(group.first=="Фон") {
            auto *create=new QPushButton("Создать свой градиент");create->setObjectName("createGradient");
            auto *edit=new QPushButton("Изменить выбранный градиент");edit->setObjectName("editGradient");
            form->addRow(create);form->addRow(edit);
            connect(create,&QPushButton::clicked,this,[this]{editGradient(false);});
            connect(edit,&QPushButton::clicked,this,[this]{editGradient(true);});
        }
        if (group.first == "Часы") {
            auto *digits = new QPushButton("Редактор цифр");
            digits->setObjectName("editDigits");
            form->addRow(digits);
            connect(digits,&QPushButton::clicked,this,&MainWindow::editDigits);
            auto *fontEditor = new QPushButton("Редактор букв");
            fontEditor->setObjectName("editInfoFont");
            form->addRow(fontEditor);
            connect(fontEditor, &QPushButton::clicked, this, &MainWindow::editFont);
        }
        if(group.first=="Рисование"){
            auto *note=new QLabel("Картины хранятся в часах и продолжают анимацию без ПК. Откройте редактор, чтобы выбрать шарики, цвет и эффекты.");note->setProperty("role","hint");note->setWordWrap(true);form->addRow(note);
            auto *drawing=new QPushButton("Открыть редактор картины");drawing->setObjectName("editDrawing");drawing->setProperty("action",true);form->addRow(drawing);connect(drawing,&QPushButton::clicked,this,&MainWindow::editDrawing);
        }
        if(group.first=="Wi-Fi") {
            qobject_cast<QCheckBox*>(m_fields["apOnly"])->setAccessibleName("Точка BallClock без роутера");
            auto *security=new QPushButton("Пароль точки BallClock · WPA2");security->setObjectName("apSecurity");security->setProperty("action",true);form->addRow(security);connect(security,&QPushButton::clicked,this,&MainWindow::editApPassword);
            m_scanButton=new QPushButton("Обновить список доступных сетей");m_scanButton->setObjectName("scanWifiNetworks");m_scanButton->setProperty("action",true);form->addRow(m_scanButton);
            m_scanStatus=new QLabel("Список получают сами часы. Для скрытой сети можно ввести имя вручную.");m_scanStatus->setObjectName("wifiScanStatus");m_scanStatus->setWordWrap(true);form->addRow(m_scanStatus);
            connect(m_scanButton,&QPushButton::clicked,this,[this]{if(!m_clock->isReady()){m_scanStatus->setText("Сначала подключитесь к часам по USB или IP.");return;}m_scanRequested=true;m_scanStatus->setText("Запускаем поиск сетей 2,4 ГГц…");});
        }
    }
    auto *internetCard=new QGroupBox("ДАННЫЕ И РАСПИСАНИЕ");auto *internetLayout=new QVBoxLayout(internetCard);internetLayout->setSpacing(14);
    auto *internetHint=new QLabel("Выберите город, валюты и нужные экраны. Частота загрузки данных и длительность показа настраиваются отдельно. Часы получают данные сами через домашний роутер.");internetHint->setWordWrap(true);internetHint->setProperty("role","hint");internetLayout->addWidget(internetHint);
    m_feedSummary=new QLabel("Подключите часы, чтобы прочитать интернет-настройки.");m_feedSummary->setWordWrap(true);m_feedSummary->setObjectName("feedSummary");internetLayout->addWidget(m_feedSummary);
    auto *internet=new QPushButton("Настроить интернет-экраны");internet->setObjectName("internetSettings");internet->setProperty("action",true);internetLayout->addWidget(internet);m_pageLayouts[5]->addWidget(internetCard);connect(internet,&QPushButton::clicked,this,&MainWindow::editInternet);
    for(auto *page:m_pageLayouts)page->addStretch();
}

void MainWindow::editInternet(){
    if(!m_clock->isReady()||m_feeds.value("version").toInt()!=1){QMessageBox::information(this,"Интернет","Подключите часы с прошивкой интернет-экранов 1.9 или новее.");return;}
    FeedEditor editor(m_desired,this);m_feedEditing=true;editor.updateLive(m_feeds);
    editor.command=[this,&editor](QString command){if(m_feedCommands.size()>=8){editor.showMessage("Дождитесь завершения предыдущих команд.");return;}m_feedCommands<<command;editor.showMessage("Команда в очереди. Ожидание ответа часов…");};
    const auto connection=connect(m_clock,&ClockTransport::stateReceived,&editor,[&editor](const QJsonObject &state){editor.updateLive(state.value("feeds").toObject());});
    connect(m_clock,&ClockTransport::failure,&editor,[&editor](const QString &error){editor.showFailure(error);});
    int accepted=editor.exec();disconnect(connection);m_feedEditing=false;m_feedCommands.clear();
    if(accepted==QDialog::Accepted){for(auto it=editor.result.begin();it!=editor.result.end();++it)changed(it.key(),valueText(it.value()));apply();}
}

void MainWindow::editApPassword(){
    if(!m_clock->isReady()||!m_telemetry.value("apPasswordSupported").toInt()){QMessageBox::information(this,"Пароль точки","Подключите часы с прошивкой 2.0 или новее. Пароль роутера не заменяет пароль точки BallClock.");return;}
    if(m_clock->isBusy()||!m_dirty.isEmpty()||m_applying){log("Дождитесь сохранения настроек и завершения запросов.");return;}
    QScopedValueRollback<bool> editing(m_artEditing,true);ApSecurityDialog dialog(m_telemetry.value("apSecured").toInt()!=0,this);const int accepted=dialog.exec();
    if(accepted!=QDialog::Accepted||!dialog.change)return;
    if(QMessageBox::question(this,"Применить защиту BallClock?",dialog.password.isEmpty()?"Точка BallClock станет доступна БЕЗ пароля. Продолжить?":"Пароль будет сохранён в часах. Устройства отключатся от точки BallClock; подключитесь к ней с новым паролем. Продолжить?")!=QMessageBox::Yes)return;
    if(!m_clock->isReady()||m_clock->isBusy()){log("Соединение изменилось; повторите настройку пароля точки.");return;}
    m_apPasswordApplying=true;m_clock->send({"ap_password "+dialog.password});dialog.password.fill(QChar(0));
}

void MainWindow::setupWireless() {
    auto *socket = new QUdpSocket(this);
    socket->bind(QHostAddress::AnyIPv4, 0);
    auto *timer = new QTimer(this);
    auto search = [this, socket] {
        if (!m_autoConnect || m_clock != m_wifi || m_wifi->isOpen() || m_closing) return;
        for (const auto &iface : QNetworkInterface::allInterfaces()) {
            if (!iface.flags().testFlag(QNetworkInterface::IsRunning)) continue;
            for (const auto &entry : iface.addressEntries()) {
                if (entry.ip().isPrivateUse() && !entry.broadcast().isNull())
                    socket->writeDatagram("BALLCLOCK/3", entry.broadcast(), 4210);
            }
        }
    };
    connect(socket, &QUdpSocket::readyRead, this, [this, socket] {
        while (socket->hasPendingDatagrams()) {
            const auto packet = socket->receiveDatagram();
            if (!m_autoConnect || m_clock != m_wifi || m_wifi->isOpen() ||
                packet.senderPort() != 4210 || packet.data() != "BALLCLOCK/3" ||
                !packet.senderAddress().isPrivateUse()) continue;
            const QString ip = packet.senderAddress().toString();
            m_networkAddress->setText(ip);
            m_wifi->open(ip);
        }
    });
    connect(timer, &QTimer::timeout, this, search);
    connect(timer, &QTimer::timeout, this, [this] {
        if (!m_autoConnect || m_clock != m_wifi || m_wifi->isOpen() || m_closing) return;
        const QString host = m_networkAddress->text().trimmed();
        if (host == "192.168.4.1" || QHostAddress(host).isPrivateUse() || host == "ballclock.local")
            QTimer::singleShot(700,this,[this,host] {
                if (m_autoConnect && m_clock==m_wifi && !m_wifi->isOpen() && !m_closing)
                    m_wifi->open(host);
            });
    });
    timer->start(3500);
    QTimer::singleShot(0,this,search);
    connect(m_wifi, &ClockTransport::stateReceived, this, [this](const QJsonObject &state) {
        const auto t = state.value("t").toObject();
        if (t.value("ap").toInt() && t.value("wifi").toInt()!=2 && !m_joining &&
            !m_wifiScanning && !m_scanRequested && m_scanStatus->property("started").isNull()) {
            m_scanStatus->setProperty("started", true);
            m_tabs->setCurrentIndex(4);
            m_scanRequested = true;
        }
        if (t.value("wifi").toInt()==2 && t.value("internet").toInt()) {
            const QString ip=t.value("ip").toString();
            if (!QHostAddress(ip).isPrivateUse()) return;
            profileStore().setValue("clockAddress",ip);
            m_joining = false;
            if (m_wifi->host()=="192.168.4.1" && ip!=m_wifi->host() && m_networkAddress->text()!=ip) {
                m_networkAddress->setText(ip);
                m_scanStatus->setText("Интернет доступен. Возвращаемся в домашнюю сеть…");
                m_autoConnect = true;
                const QString ssid=state.value("s").toObject().value("ssid").toString();
                if (!ssid.isEmpty()) {
                    auto *join = new QProcess(this);
                    connect(join, &QProcess::finished, join, &QObject::deleteLater);
                    join->start("netsh.exe", {"wlan","connect","name="+ssid});
                }
            }
        } else if (m_joining) {
            m_scanStatus->setText(t.value("wifi").toInt()==2 ? "Подключено к роутеру. Проверяем интернет…" :
                                  "Ожидаем подключения. Проверьте имя сети и пароль.");
        }
    });
}

void MainWindow::editFirmware() {
    if (m_clock!=m_wifi || !m_wifi->isReady()) {
        QMessageBox::information(this,"Обновление","Подключитесь к часам по Wi-Fi.");
        return;
    }
    QScopedValueRollback<bool> editing(m_artEditing,true);
    QDialog dialog(this);
    dialog.setWindowTitle("Обновление прошивки BallClock");
    auto *layout=new QVBoxLayout(&dialog);
    auto *status=new QLabel("Установленная версия " + m_firmwareVersion);
    status->setWordWrap(true);
    status->setMinimumWidth(390);
    auto *check=new QPushButton("Проверить обновления на GitHub");
    auto *file=new QPushButton("Выбрать файл OTA");
    auto *install=new QPushButton("Установить обновление");
    auto *progress=new QProgressBar;
    layout->addWidget(status);
    layout->addWidget(check);
    layout->addWidget(file);
    layout->addWidget(progress);
    layout->addWidget(install);
    install->setEnabled(false);
    QByteArray image;
    QNetworkAccessManager network;
    network.setTransferTimeout(30000);
    auto setBusy=[&](bool busy) {
        check->setEnabled(!busy);
        file->setEnabled(!busy);
        install->setEnabled(!busy && !image.isEmpty());
    };
    connect(file,&QPushButton::clicked,&dialog,[&] {
        const QString path=QFileDialog::getOpenFileName(&dialog,"Подписанная прошивка",{},"BallClock OTA (*.bin)");
        if (path.isEmpty()) return;
        QFile input(path);
        image.clear();
        if (input.open(QIODevice::ReadOnly) && input.size() <= 1044724) image=input.readAll();
        status->setText(image.isEmpty() ? "Ошибка чтения файла" : QFileInfo(path).fileName());
        setBusy(false);
    });
    connect(check,&QPushButton::clicked,&dialog,[&] {
        image.clear();
        setBusy(true);
        status->setText("Проверяем последнюю версию…");
        auto *reply=network.get(QNetworkRequest(QUrl("https://api.github.com/repos/Apdulium-beep/BallClock/releases/latest")));
        connect(reply,&QNetworkReply::finished,&dialog,[&,reply] {
            auto release=QJsonDocument::fromJson(reply->readAll()).object();
            reply->deleteLater();
            QString tag=release.value("tag_name").toString();
            if (tag.startsWith('v')) tag.remove(0,1);
            if (release.isEmpty()) {
                status->setText("Не удалось проверить GitHub. Выберите файл OTA.");
            } else if (QVersionNumber::fromString(tag)<=QVersionNumber::fromString(m_firmwareVersion)) {
                status->setText("Обновлений нет. Версия "+m_firmwareVersion);
            } else {
                for (auto item:release.value("assets").toArray()) {
                    auto asset=item.toObject();
                    QString url=asset.value("browser_download_url").toString();
                    if (asset.value("name").toString()!="BallClock-ESP8266-OTA-"+tag+".bin" ||
                        !url.startsWith("https://github.com/Apdulium-beep/BallClock/releases/download/")) continue;
                    auto *download=network.get(QNetworkRequest(QUrl(url)));
                    connect(download,&QNetworkReply::finished,&dialog,[&,download,tag] {
                        if (download->error()==QNetworkReply::NoError) image=download->readAll();
                        download->deleteLater();
                        status->setText(image.isEmpty() ? "Ошибка загрузки" : "Доступна версия "+tag);
                        setBusy(false);
                    });
                    return;
                }
                status->setText("В релизе отсутствует файл OTA для BallClock.");
            }
            setBusy(false);
        });
    });
    connect(install,&QPushButton::clicked,&dialog,[&] {
        setBusy(true);
        status->setText("Проверка подписи и установка. Оставьте часы включёнными.");
        m_wifi->installFirmware(image);
    });
    connect(m_wifi,&WifiClock::updateProgress,progress,&QProgressBar::setValue);
    connect(m_wifi,&ClockTransport::failure,&dialog,[&](const QString &error) {
        status->setText(error);
        setBusy(false);
    });
    connect(m_wifi,&WifiClock::rebooting,&dialog,[&] {
        status->setText("Часы приняли прошивку. Ожидаем перезапуска…");
        m_autoConnect=true;
        connect(m_wifi,&ClockTransport::stateReceived,&dialog,[&](const QJsonObject &state) {
            status->setText("Часы подключены. Версия "+state.value("firmware_version").toString());
        });
    });
    dialog.exec();
}

void MainWindow::editDigits() {
    QScopedValueRollback<bool> editing(m_artEditing,true);
    QDialog d(this);
    d.setWindowTitle("Свой шрифт · цифры");
    d.resize(530,600);
    auto *box=new QVBoxLayout(&d);
    auto *bar=new QHBoxLayout;
    box->addLayout(bar);
    auto *pick=new QComboBox;
    for(int i=0;i<10;++i) pick->addItem(QString::number(i));
    bar->addWidget(new QLabel("Цифра"));
    bar->addWidget(pick,1);
    auto *base=new QComboBox;
    base->addItems({"Прямой 4×5","Диагональный"});
    bar->addWidget(base,2);
    auto *copy=new QPushButton("Взять за основу");
    bar->addWidget(copy);
    auto *board=new QWidget;
    board->setFixedSize(270,236);
    board->setStyleSheet("background:#0b1018;border-radius:14px;");
    board->setAttribute(Qt::WA_StyledBackground);
    box->addWidget(board,0,Qt::AlignCenter);
    auto *preview=new LedMatrixWidget;
    box->addWidget(preview,1);
    auto *note=new QLabel("Нажимайте на шарики. Шаблон заменяет только выбранную цифру.");
    note->setWordWrap(true);
    box->addWidget(note);
    auto *buttons=new QHBoxLayout;
    box->addLayout(buttons);
    auto *clear=new QPushButton("Очистить цифру");
    auto *applyFont=new QPushButton("Применить свой шрифт");
    applyFont->setProperty("primary",true);
    buttons->addWidget(clear);
    buttons->addWidget(applyFont,1);
    QByteArray data=m_desired.value("digitFont").toString().toLatin1();
    if(data.size()!=50) data=DIGIT_CLASSIC;
    QToolButton *tiles[5][4]={};
    auto refresh=[&] {
        int n=pick->currentIndex();
        for(int y=0;y<5;++y) for(int x=0;x<4;++x)
            tiles[y][x]->setChecked(digitBits(data[n*5+y])&(1<<x));
        QByteArray rgb(geo::LED_COUNT*3,0);
        const int nums[]={1,n,4,5}, starts[]={1,5,11,15};
        for(int i=0;i<geo::LED_COUNT;++i){
            int y=geo::ledRow[i]-1;
            if(y<0||y>=5) continue;
            int g=(geo::ledX[i]+y-2)/2;
            bool on=(y==1&&g==9)||(y==3&&g==10);
            for(int j=0;j<4;++j){
                int bits=digitBits(data[nums[j]*5+y]);
                int col=g-starts[j]-(j==0&&y==4&&(bits&1))+(j==3&&y==0&&(bits&8));
                if(col>=0&&col<4&&(bits&(1<<col))) on=true;
            }
            const int color=on?0xe9fff7:0x233044;
            for(int c=0;c<3;++c) rgb[i*3+c]=char(color>>(16-8*c));
        }
        preview->setFrame(rgb);
    };
    for(int y=0;y<5;++y) for(int x=0;x<4;++x){
        auto *b=tiles[y][x]=new QToolButton(board);
        b->setGeometry(90+42*x-21*y,22+36*y,38,38);
        b->setAccessibleName(QString("Ряд %1, шарик %2").arg(y+1).arg(x+1));
        b->setStyleSheet("QToolButton{padding:0;border:1px solid #40546b;border-radius:19px;background:#233044;}QToolButton:checked{background:#e9fff7;}QToolButton:hover{border:2px solid #91e0c2;}");
        b->setCheckable(true);
        connect(b,&QToolButton::clicked,&d,[&,x,y]{
            int i=pick->currentIndex()*5+y;
            data[i]="0123456789abcdef"[digitBits(data[i])^(1<<x)];
            refresh();
        });
    }
    const auto saved=profileStore().value("digitFontCopy").toByteArray();
    if(saved.size()==50 && saved!=data){
        auto *load=new QPushButton("Загрузить копию с ПК");
        buttons->insertWidget(0,load);
        connect(load,&QPushButton::clicked,&d,[&,saved]{data=saved;refresh();});
    }
    connect(pick,&QComboBox::currentIndexChanged,&d,refresh);
    connect(copy,&QPushButton::clicked,&d,[&]{
        int pos=pick->currentIndex()*5;
        data.replace(pos,5,(base->currentIndex()?DIGIT_DIAG:DIGIT_CLASSIC)+pos,5);
        refresh();
    });
    connect(clear,&QPushButton::clicked,&d,[&]{data.replace(pick->currentIndex()*5,5,"00000");refresh();});
    connect(applyFont,&QPushButton::clicked,&d,[&]{
        if(m_clock->isReady()&&!m_state.contains("digitFont")){
            note->setText("Для своего шрифта нужна прошивка 3.1u.");return;
        }
        profileStore().setValue("digitFontCopy",data);
        changed("digitFont",QString::fromLatin1(data));
        auto *combo=qobject_cast<QComboBox*>(m_fields.value("font"));
        combo->setCurrentIndex(3);
        changed("font","3");
        d.accept();
    });
    refresh();
    d.exec();
}

void MainWindow::editFont() {
    QScopedValueRollback<bool> editing(m_artEditing, true);
    QByteArray data = profileStore().value("infoFont").toByteArray();
    if (!infoCustomValid(data.constData(), data.size())) data.fill('f', INFO_CUSTOM_SIZE);
    auto settings = profileStore();

    QDialog dialog(this);
    dialog.setWindowTitle("Редактор букв BallClock");
    dialog.resize(640, 470);
    auto *layout = new QVBoxLayout(&dialog);
    auto *picker = new QComboBox;
    for (const char *symbol = infofont::KEYS; *symbol; ++symbol)
        picker->addItem(QString(QChar::fromLatin1(*symbol)));
    layout->addWidget(new QLabel("Символ"));
    layout->addWidget(picker);

    auto *grid = new QGridLayout;
    layout->addLayout(grid);
    QToolButton *tiles[INFO_GLYPH_HEIGHT][INFO_MASK_WIDTH] = {};
    auto refresh = [&] {
        for (int row = 0; row < INFO_GLYPH_HEIGHT; ++row) {
            const int pos = (picker->currentIndex() * INFO_GLYPH_HEIGHT + row) * 3;
            uint16_t bits = infoDecodeRow(data.constData() + pos);
            if (bits == INFO_DEFAULT_ROW)
                bits = infofont::rowMask(infofont::KEYS[picker->currentIndex()], row);
            for (int x = row % 2; x < INFO_MASK_WIDTH; x += 2)
                tiles[row][x]->setChecked(bits & (1u << x));
        }
    };
    for (int row = 0; row < INFO_GLYPH_HEIGHT; ++row) {
        for (int x = row % 2; x < INFO_MASK_WIDTH; x += 2) {
            auto *tile = new QToolButton;
            tiles[row][x] = tile;
            tile->setCheckable(true);
            tile->setFixedSize(28, 28);
            tile->setStyleSheet("QToolButton { border-radius:14px; background:#344b63; }"
                                "QToolButton:checked { background:#e9fff7; }");
            tile->setAccessibleName(QString("Ряд %1, точка %2").arg(row + 1).arg(x / 2 + 1));
            grid->addWidget(tile, row, x, 1, 2);
            connect(tile, &QToolButton::clicked, &dialog, [&, row] {
                uint16_t bits = 0;
                for (int col = row % 2; col < INFO_MASK_WIDTH; col += 2)
                    if (tiles[row][col]->isChecked()) bits |= 1u << col;
                const int pos = (picker->currentIndex() * INFO_GLYPH_HEIGHT + row) * 3;
                data.replace(pos, 3, QByteArray::number(bits, 16).rightJustified(3, '0'));
                settings.setValue("infoFont", data);
            });
        }
    }
    connect(picker, &QComboBox::currentIndexChanged, &dialog, refresh);
    auto *restore = new QPushButton("Сбросить выбранную букву");
    connect(restore, &QPushButton::clicked, &dialog, [&] {
        const int length = INFO_GLYPH_HEIGHT * 3;
        data.replace(picker->currentIndex() * length, length, QByteArray(length, 'f'));
        settings.setValue("infoFont", data);
        refresh();
    });
    layout->addWidget(restore);
    layout->addWidget(new QLabel("Текст на табло  ·  латиница, цифры и знаки"));
    auto *sample = new QLineEdit("KHWNM");
    sample->setMaxLength(32);
    layout->addWidget(sample);
    auto *preview = new LedMatrixWidget;
    preview->setMinimumHeight(145);
    layout->addWidget(preview, 1);

    auto *status = new QLabel("Правки сохраняются на компьютере автоматически.");
    status->setWordWrap(true);
    layout->addWidget(status);
    auto *upload = new QPushButton("Отправить шрифт на часы");
    layout->addWidget(upload);
    auto *transport = m_clock;
    bool sending = false;
    connect(upload, &QPushButton::clicked, &dialog, [&] {
        if (!transport->isReady() || transport->isBusy()) {
            status->setText("Подключите часы по USB или Wi-Fi и дождитесь завершения обмена.");
            return;
        }
        if (!m_customFontSupported) {
            status->setText("Для сохранения шрифта установите прошивку с поддержкой редактора.");
            return;
        }
        sending = true;
        upload->setEnabled(false);
        status->setText("Отправляю шрифт на часы…");
        transport->send({"font put " + QString::fromLatin1(data)});
    });
    auto finish = [&](const QString &message) {
        if (!sending) return;
        sending = false;
        upload->setEnabled(true);
        status->setText(message);
    };
    connect(transport, &ClockTransport::completed, &dialog, [&] { finish("Шрифт сохранён в памяти часов."); });
    connect(transport, &ClockTransport::failure, &dialog, [&](const QString &error) { finish(error); });
    connect(transport, &ClockTransport::readyChanged, &dialog, [&](bool ready) {
        if (!ready) finish("Часы отключились. Правки сохранены на компьютере.");
    });

    QElapsedTimer elapsed;
    elapsed.start();
    QTimer ticker;
    auto render = [&] {
        memcpy(infoCustomFont, data.constData(), INFO_CUSTOM_SIZE);
        const QByteArray text = sample->text().toUpper().toLatin1();
        const int start = infoTextStart(text.constData(), geo::W, elapsed.elapsed() % 6000, 6000);
        uint64_t rows[INFO_GLYPH_HEIGHT];
        const uint8_t style = m_desired.value("font").toInt() == 1 ? 1 : 2;
        infoRaster(text.constData(), style, start, rows);
        QByteArray rgb(geo::LED_COUNT * 3, 0);
        for (int led = 0; led < geo::LED_COUNT; ++led) {
            const int y = geo::ledRow[led] - infofont::TOP_ROW;
            if (y >= 0 && y < INFO_GLYPH_HEIGHT && (rows[y] & (uint64_t(1) << geo::ledX[led]))) {
                rgb[led * 3] = char(233);
                rgb[led * 3 + 1] = char(255);
                rgb[led * 3 + 2] = char(247);
            }
        }
        preview->setFrame(rgb);
    };
    connect(sample, &QLineEdit::textChanged, &dialog, [&] { elapsed.restart(); render(); });
    connect(&ticker, &QTimer::timeout, &dialog, render);
    refresh();
    render();
    ticker.start(55);
    dialog.exec();
}

void MainWindow::editDrawing(){
    if(!m_clock->canStream()||m_clock->isBusy()||m_applying){QMessageBox::information(this,"Рисование","Подключите часы и дождитесь завершения запросов.");return;}
    const int slot=m_desired.value("drawSlot").toInt();
    if(m_desired.value("bmode").toInt()!=4||!m_artScenes.contains(slot)){changed("bmode","4");apply();QMessageBox::information(this,"Рисование","Включён режим рисования. Дождитесь чтения картины и откройте редактор ещё раз.");return;}
    m_artEditing=true;const auto names=m_art.value("names").toArray();ArtEditor editor(slot<names.size()?names[slot].toString():QString(),m_artScenes.value(slot),this);
    const int result=editor.exec();m_artEditing=false;if(result!=QDialog::Accepted)return;
    if(m_clock->isBusy()){QMessageBox::warning(this,"Рисование","Соединение занято. Картина не сохранена.");return;}
    const QString name=editor.name->text().trimmed();
    for(int i=0;i<names.size();++i)if(i!=slot&&names[i].toString().compare(name,Qt::CaseInsensitive)==0){QMessageBox::warning(this,"Рисование","Такое имя уже есть. Картина не сохранена.");return;}
    changed("bmode","4");changed("drawSlot",QString::number(slot));
    QStringList commands;commands<<"state"<<"art put "+QString::number(slot)+" "+name+"|"+QString::fromLatin1(editor.encoded());
    m_sent=m_dirty;for(auto it=m_sent.begin();it!=m_sent.end();++it)commands<<"set "+it.key()+" "+it.value();commands<<"save"<<"state";
    m_applying=true;m_apply->setEnabled(false);m_clock->send(commands);
}

void MainWindow::updateGradientChoices() {
    auto *combo=qobject_cast<QComboBox *>(m_fields.value("pal"));
    while(combo->count()<17)combo->addItem("");
    auto *model=qobject_cast<QStandardItemModel *>(combo->model());
    for(int i=0;i<GRADIENT_SLOTS;++i) {
        const QString text=m_desired.value("grad"+QString::number(i)).toString();
        const bool valid=!text.isEmpty()&&gradientValid(text.toUtf8().constData());
        combo->setItemText(9+i,valid?text.section('|',0,0):QString("Свободное место %1").arg(i+1));
        if(model)model->item(9+i)->setEnabled(valid);
    }
}

void MainWindow::editGradient(bool existing) {
    int slot=m_desired.value("pal").toInt()-9;
    if(!existing) {for(slot=0;slot<GRADIENT_SLOTS;++slot)if(m_desired.value("grad"+QString::number(slot)).toString().isEmpty())break;}
    if(slot<0||slot>=GRADIENT_SLOTS) {QMessageBox::information(this,"Свои градиенты",existing?"Выберите свой сохранённый градиент в палитре.":"Все 8 мест заняты. Измените или удалите один из своих градиентов.");return;}
    const QString key="grad"+QString::number(slot),stored=m_desired.value(key).toString();
    uint32_t colors[4]={0xff6248,0x8028a0,0x38c3ff,0x152544};
    if(existing&&!gradientColors(stored.toUtf8().constData(),colors))return;
    QDialog dialog(this);dialog.setWindowTitle("Свой градиент — хранится в часах");
    auto *layout=new QVBoxLayout(&dialog);auto *name=new QLineEdit(existing?stored.section('|',0,0):QString());
    name->setObjectName("gradientName");name->setPlaceholderText("Название градиента");name->setMaxLength(64);layout->addWidget(name);
    auto *strip=new QLabel;strip->setMinimumHeight(40);layout->addWidget(strip);
    auto paint=[&]{QStringList stops;for(int i=0;i<4;++i)stops<<QString("stop:%1 #%2").arg(i/3.0).arg(colors[i],6,16,QChar('0'));strip->setStyleSheet("border-radius:8px;background:qlineargradient(x1:0,y1:0,x2:1,y2:0,"+stops.join(',')+");");};paint();
    for(int i=0;i<4;++i){auto *color=new QPushButton(QString("Цвет %1 — выбрать").arg(i+1));color->setObjectName("gradientStop"+QString::number(i));color->setStyleSheet("background:"+QColor::fromRgb(colors[i]).name());layout->addWidget(color);
        connect(color,&QPushButton::clicked,&dialog,[&,i,color]{const QColor picked=QColorDialog::getColor(QColor::fromRgb(colors[i]),&dialog,"Цвет градиента",QColorDialog::DontUseNativeDialog);if(!picked.isValid())return;colors[i]=picked.rgb()&0xffffff;color->setStyleSheet(colorChipStyle(picked));paint();});}
    auto *error=new QLabel;error->setWordWrap(true);layout->addWidget(error);
    if(existing){auto *remove=new QPushButton("Удалить градиент");layout->addWidget(remove);connect(remove,&QPushButton::clicked,&dialog,[&]{if(QMessageBox::question(&dialog,"Удаление","Удалить этот градиент из часов?")!=QMessageBox::Yes)return;changed(key,"");if(m_desired.value("pal").toInt()==9+slot)changed("pal","0");dialog.accept();});}
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{QStringList stops;for(auto color:colors)stops<<QString("%1").arg(color,6,16,QChar('0'));const QString clean=name->text().trimmed(),encoded=clean+"|"+stops.join(',');
        if(!gradientValid(encoded.toUtf8().constData())){error->setText("Введите имя до 32 русских букв (64 байта), без символа | и управляющих символов.");return;}
        for(int i=0;i<8;++i)if(i!=slot&&m_desired.value("grad"+QString::number(i)).toString().section('|',0,0).compare(clean,Qt::CaseInsensitive)==0){error->setText("Такое имя уже есть. Выберите другое.");return;}
        changed(key,encoded);changed("pal",QString::number(9+slot));changed("bmode","1");dialog.accept();});
    dialog.exec();m_loading=true;updateGradientChoices();qobject_cast<QComboBox *>(m_fields.value("pal"))->setCurrentIndex(m_desired.value("pal").toInt());qobject_cast<QComboBox *>(m_fields.value("bmode"))->setCurrentIndex(m_desired.value("bmode").toInt());m_loading=false;
}

void MainWindow::changed(const QString &key, const QString &value) {
    if (m_loading) return;
    m_autoSaveBlocked=false;
    if(key!="pass") {
        QWidget *w=m_fields.value(key);
        const bool number=key!="ssid"&&(qobject_cast<QCheckBox *>(w) || qobject_cast<QComboBox *>(w) || qobject_cast<QSpinBox *>(w));
        m_desired.insert(key,number ? QJsonValue(value.toInt()) : QJsonValue(value));
    }
    m_haveLocalProfile=true; persistProfile();
    if (key == "pass" && value.isEmpty()) m_dirty.remove(key);
    else if (value == valueText(m_state.value(key))) m_dirty.remove(key);
    else m_dirty[key] = value;
    m_apply->setEnabled(m_clock->canStream() && !m_dirty.isEmpty());
    m_apply->setText(m_clock->canStream() ? "Сохраняются изменения..." : "Сохранено в Qt; подключите часы");
    m_debounce->start();
}

void MainWindow::adoptState(const QJsonObject &state) {
    m_customFontSupported = state.value("custom_font").toBool();
    const bool fromDevice=state.contains("protocol");
    if (fromDevice) {
        m_firmwareVersion = state.value("firmware_version").toString();
        if (m_clock == m_wifi && m_wifi->isReady()) {
            for (const auto &key : state.value("s").toObject().keys()) {
                if (!m_dirty.contains(key)) m_desired.insert(key, state.value("s").toObject().value(key));
            }
        }
        m_lastState.restart(); m_state=state.value("s").toObject(); m_telemetry=state.value("t").toObject();
        const auto scan=state.value("scan").toObject();
        m_wifiScanning=scan.value("scanning").toInt()!=0;
        m_scanButton->setEnabled(scan.value("supported").toInt()==1&&!scan.value("scanning").toInt());
        if(scan.value("supported").toInt()==1){
            auto *combo=qobject_cast<QComboBox*>(m_fields.value("ssid"));const QSignalBlocker block(combo);const QSignalBlocker editBlock(combo->lineEdit());const QString current=combo->currentText();
            QStringList names;for(auto name:scan.value("nets").toArray())if(name.isString()&&!name.toString().isEmpty()&&!names.contains(name.toString()))names<<name.toString();
            QStringList previous;for(int i=0;i<combo->count();++i)previous<<combo->itemText(i);
            if(names!=previous){combo->clear();combo->addItems(names);combo->setEditText(current);}
            m_scanStatus->setText(scan.value("scanning").toInt()?"Поиск сетей… Точка BallClock остаётся включена.":!scan.value("error").toString().isEmpty()?"Поиск не удался. Повторите обновление списка.":names.isEmpty()?"Список пуст. Нажмите «Обновить список». Скрытую сеть можно ввести вручную.":QString("Найдено сетей: %1. Выберите сеть, укажите пароль и примените подключение.").arg(names.size()));
        }else m_scanStatus->setText("Для поиска сетей обновите прошивку часов до 1.9.1.");
        m_feeds=state.value("feeds").toObject();
        if(m_feedSummary)m_feedSummary->setText(m_feeds.value("version").toInt()==1?(m_state.value("netData").toInt()?"Интернет-экраны включены. Город, источники и расписание доступны в настройках ниже.":"Интернет-экраны выключены. Включите нужные экраны и выберите свой город в настройках."):"Подключите часы с прошивкой интернет-экранов, чтобы настроить данные и расписание.");
        for(const auto &key:feedSettingKeys())if(m_state.contains(key)&&!m_dirty.contains(key))m_desired.insert(key,m_state.value(key));
        if(m_state.value("netAutoTZ").toInt()&&!m_dirty.contains("gmt"))m_desired.insert("gmt",m_state.value("gmt"));
        m_art=state.value("art").toObject();const QByteArray art=m_art.value("data").toString().toLatin1();
        if(artDataValid(art.constData())){const int slot=m_state.value("drawSlot").toInt();if(m_artScenes.value(slot)!=art){m_artScenes[slot]=art;profileStore().setValue("artScene"+QString::number(slot),art);}}
        QJsonObject artNames{{"names",m_art.value("names")}};const auto namesBytes=QJsonDocument(artNames).toJson(QJsonDocument::Compact);if(profileStore().value("artNames").toByteArray()!=namesBytes)profileStore().setValue("artNames",namesBytes);
        if(m_state.contains("digitFont") && !m_dirty.contains("digitFont"))
            m_desired.insert("digitFont",m_state.value("digitFont"));
        // The library belongs to the clock, never replay stale profile copies.
        for(int i=0;i<GRADIENT_SLOTS;++i){const QString key="grad"+QString::number(i);if(m_state.contains(key)&&!m_dirty.contains(key))m_desired.insert(key,m_state.value(key));}
        if(!m_haveLocalProfile) { m_desired=m_state; m_haveLocalProfile=true; persistProfile(); }
        for(auto it=m_fields.begin();it!=m_fields.end();++it) {
            if(it.key()=="pass" || !m_desired.contains(it.key())) continue;
            const QString desired=valueText(m_desired.value(it.key()));
            if(desired==valueText(m_state.value(it.key()))) m_dirty.remove(it.key());
            else m_dirty[it.key()]=desired;
        }
        if(!m_clock->canStream()) m_status->setText("Нужна совместимая прошивка: передача изображения из Qt на часы.");
        if(m_clock==m_usb && (m_telemetry.value("wifi").toInt()==2 || m_telemetry.value("ap").toInt()==1)) {
            const QString ip=m_telemetry.value("ip").toString();
            if(!ip.isEmpty() && ip!="0.0.0.0") { m_networkAddress->setText(ip); profileStore().setValue("clockAddress",ip); }
        }
    }
    m_loading = true;
    updateGradientChoices();
    const auto artNames=m_art.value("names").toArray();auto *artCombo=qobject_cast<QComboBox *>(m_fields.value("drawSlot"));
    for(int i=0;i<artCombo->count();++i)artCombo->setItemText(i,i<artNames.size()&&!artNames[i].toString().isEmpty()?artNames[i].toString():QString("Свободная картина %1").arg(i+1));
    for (auto it = m_fields.begin(); it != m_fields.end(); ++it) {
        if (!m_desired.contains(it.key())) continue;
        const auto value = m_desired.value(it.key()); QWidget *w = it.value();
        if (auto *c = qobject_cast<QCheckBox *>(w)) c->setChecked(value.toInt() != 0);
        else if (auto *c = qobject_cast<QComboBox *>(w)) {
            if(it.key()=="ssid")c->setEditText(value.toString());
            else if(it.key()=="gmt") {int index=c->findData(value.toInt());if(index<0){c->addItem(QString("UTC: %1 мин (нестандартно)").arg(value.toInt()),value.toInt());index=c->count()-1;}c->setCurrentIndex(index);}
            else c->setCurrentIndex(value.toInt());
        }
        else if (auto *c = qobject_cast<QSpinBox *>(w)) c->setValue(value.toInt());
        else if (auto *c = qobject_cast<QLineEdit *>(w)) c->setText(value.toString());
        else if (auto *c = qobject_cast<QPushButton *>(w)) {
            c->setProperty("rgb",value.toString()); c->setText("#" + value.toString());
            c->setStyleSheet(colorChipStyle(QColor("#"+value.toString())));
        }
    }
    m_loading = false;
    const auto t = m_telemetry;
    m_info->setText(t.isEmpty()?QString("Предпросмотр работает и без подключения. Подключите часы, чтобы прочитать их состояние."):QString("На часах %1\nДатчик: %2 · Ночной режим: %3\nIP: %4")
                   .arg(t.value("time").toString()).arg(t.value("adc").toInt())
                   .arg(t.value("night").toInt() ? "активен" : "не активен").arg(t.value("ip").toString()));
}

void MainWindow::apply() {
    if(m_autoSaveBlocked && sender()!=m_apply) return;
    m_autoSaveBlocked=false;
    if (m_applying || !m_clock->canStream() || m_dirty.isEmpty()) return;
    if (m_clock->isBusy()) { QTimer::singleShot(100, this, &MainWindow::apply); return; }
    QStringList commands;
    m_sent=m_dirty;
    for(auto it=m_dirty.begin();it!=m_dirty.end();++it)if(it.value().toUtf8().size()>80){commands<<"state";break;}
    for (auto it = m_dirty.begin(); it != m_dirty.end(); ++it) commands << "set " + it.key() + " " + it.value();
    commands << "save" << "state";
    m_applying = true; m_apply->setEnabled(false); m_clock->send(commands);
}

void MainWindow::poll() {
    if(m_artEditing)return;
    if (!m_clock->isReady() || !m_clock->canStream() || m_clock->isBusy()) return;
    if(!m_dirty.isEmpty()) { if(!m_autoSaveBlocked && !m_debounce->isActive()) apply(); return; }
    if(m_disconnectRequested || m_closing) { m_stopping=true; m_clock->send({"stop"}); return; }
    if(m_wifiJoinRequested) { m_wifiJoinRequested=false; m_clock->send({"wifi_connect"}); return; }
    if(m_scanRequested){m_scanRequested=false;m_scanSending=true;m_wifiScanning=true;m_clock->send({"wifi_scan","state"});return;}
    if(!m_timeSynced) {
        m_timeSynced=true;
        if(m_telemetry.value("synced").toInt())return;
        m_clock->send({QString("time %1 %2").arg(QDateTime::currentSecsSinceEpoch()).arg(m_desired.value("gmt").toInt()),"save","state"});
        return;
    }
    if(m_wifiScanning){if(m_lastState.elapsed()>1000)m_clock->send({"state"});return;} // Poll scan completion, but never stream pixels during it.
    if(!m_feedCommands.isEmpty()){m_clock->send({m_feedCommands.takeFirst(),"state"});return;}
    if(m_lastState.elapsed()>1000) { m_clock->send({"state"}); return; }
    if(m_feedEditing||m_desired.value("netData").toInt()){if(m_lastFrame.elapsed()>250)m_clock->send({"frame"});return;}
    renderPreview();
    m_clock->sendPixels(m_raw);
}

void MainWindow::persistProfile() {
    QJsonObject profile=m_desired; profile.remove("pass");profile.remove("apPass");
    profileStore().setValue("profile",QJsonDocument(profile).toJson(QJsonDocument::Compact));
}

void MainWindow::renderPreview() {
    if(m_clock->isReady()&&(m_feedEditing||m_desired.value("netData").toInt()))return;
    auto v=[this](const char *key,int fallback=0) { return m_desired.value(key).toInt(fallback); };
    ClockParameters p;
    p.drawDigits=v("drawDigits");const QByteArray art=m_artScenes.value(v("drawSlot"));if(artDataValid(art.constData()))artDecode(art.constData(),p.art);
    const QByteArray digits=m_desired.value("digitFont").toString().toLatin1();
    if(digits.size()==50) memcpy(p.digitFont,digits.constData(),50);
    p.font=v("font",1); p.color=m_desired.value("color").toString("ffffff").toUInt(nullptr,16);
    p.lead=v("lead"); p.blink=v("blink",1); p.bmode=v("bmode",1); p.pal=v("pal");
    p.bbright=v("bbright",200); p.speed=v("speed",50); p.scale=v("scale",50); p.angle=v("angle");
    p.bcolor=m_desired.value("bcolor").toString("063c6d").toUInt(nullptr,16);
    const auto gradient=m_desired.value("grad"+QString::number(p.pal-9)).toString().toUtf8();
    if(gradient.size()<int(sizeof(p.customGradient)))memcpy(p.customGradient,gradient.constData(),gradient.size());
    p.ncolor=m_desired.value("ncolor").toString("ff0000").toUInt(nullptr,16);
    const int adc=m_telemetry.value("adc").toInt(512);
    if(!v("night")) m_nightActive=false;
    else if(!m_nightActive && adc<v("nthr",50)) m_nightActive=true;
    else if(m_nightActive && adc>v("nthr",50)*1.3+5) m_nightActive=false;
    p.night=m_nightActive;
    p.bright=v("bright",100);
    if(v("autoB") && v("adcMax",1023)>v("adcMin")) {
        const int low=v("bmin",10),high=v("bmax",255);
        p.bright=qBound(qMin(low,high),low+(adc-v("adcMin"))*(high-low)/(v("adcMax",1023)-v("adcMin")),qMax(low,high));
    }
    const auto now=QDateTime::currentDateTimeUtc().addSecs(v("gmt",180)*60).time();
    QString error;
    if(!renderOnPc(p,now.hour(),now.minute(),quint32(m_animationClock.elapsed()),m_raw,m_shown,error)) {
        m_status->setText("Не удалось загрузить отрисовку ПК: "+error); return;
    }
    m_display->setFrame(m_shown);
}

void MainWindow::closeEvent(QCloseEvent *event) {
    persistProfile();
    if(!m_clock->isReady() || !m_clock->canStream()) { event->accept(); return; }
    m_closing=true; m_disconnectRequested=true;
    m_status->setText("Сохранение параметров в часах перед закрытием...");
    event->ignore();
    apply();
}
