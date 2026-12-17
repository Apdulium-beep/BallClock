#include "wificlock.h"
#include <QJsonDocument>
#include <QNetworkRequest>
#include <QNetworkProxy>
#include <QUuid>
#include <QHttpMultiPart>

WifiClock::WifiClock(QObject *parent) : ClockTransport(parent),m_client(QUuid::createUuid().toString(QUuid::WithoutBraces)) {
    m_network.setProxy(QNetworkProxy::NoProxy); // never send local clock credentials through a web proxy
}
WifiClock::~WifiClock() { close(); }

QByteArray WifiClock::form(const QList<QPair<QString,QString>> &fields) {
    QByteArray body;
    for(const auto &f:fields) {
        if(!body.isEmpty()) body+='&';
        body+=QUrl::toPercentEncoding(f.first)+'='+QUrl::toPercentEncoding(f.second);
    }
    return body;
}

bool WifiClock::open(const QString &address) {
    close();
    QString text=address.trimmed(); if(!text.contains("://")) text="http://"+text;
    m_base=QUrl(text);
    if(!m_base.isValid() || m_base.scheme()!="http" || m_base.host().isEmpty() ||
       !m_base.userInfo().isEmpty() || m_base.hasQuery() || m_base.hasFragment() ||
       (!m_base.path().isEmpty() && m_base.path()!="/")) {
        emit failure("Введите локальный IP или имя часов, например 192.168.1.50 или ballclock.local."); return false;
    }
    m_base.setPath("/"); m_open=true;
    m_queue.enqueue("state"); next();
    emit message("Подключение к часам по Wi-Fi: "+m_base.toString());
    return true;
}

void WifiClock::close() {
    m_open=false; m_ready=false; m_protocol=0; m_queue.clear(); m_pending.clear();
    if(m_reply) {
        auto *reply=m_reply; m_reply=nullptr; reply->disconnect(this); reply->abort(); reply->deleteLater();
    }
    emit readyChanged(false);
}

void WifiClock::fail(const QString &text,bool disconnected) {
    m_queue.clear(); m_pending.clear();
    if(disconnected) { m_open=false; m_ready=false; m_protocol=0; emit readyChanged(false); }
    emit failure(text);
}

void WifiClock::send(const QStringList &commands) {
    if(!m_ready) { emit failure("Сначала подключитесь к часам по Wi-Fi."); return; }
    if(isBusy()) { emit failure("Дождитесь завершения текущего запроса Wi-Fi."); return; }
    for(const auto &c:commands) {
        if(c.contains('\r') || c.contains('\n') || !(c=="state" || c=="?" || c=="save" || c=="stop" ||
           c=="wifi_connect" || c=="wifi_scan" || c=="frame" || c=="feed refresh" || c.startsWith("ap_password ") || c.startsWith("feed search ") || c.startsWith("feed show ") || c.startsWith("font put ") || c.startsWith("art put ") || c.startsWith("art delete ") || c.startsWith("set ") || c.startsWith("time "))) {
            emit failure("Неподдерживаемая команда Wi-Fi."); return;
        }
    }
    for(const auto &c:commands) m_queue.enqueue(c);
    next();
}

bool WifiClock::sendPixels(const QByteArray &rgb) {
    if(!canStream() || isBusy() || rgb.size()!=384) return false;
    m_pixels=rgb; m_pending="pixels";
    request("/api/v1/frame",form({{"rgb",QString::fromLatin1(rgb.toHex())}}),true);
    return true;
}

void WifiClock::next() {
    if(m_queue.isEmpty() || m_reply || !m_open) return;
    m_pending=m_queue.dequeue();
    if(m_pending=="state" || m_pending=="?") request("/api/v1/state");
    else if(m_pending=="frame")request("/api/v1/frame");
    else if(m_pending=="wifi_scan")request("/api/v1/wifi/scan",{},true);
    else if(m_pending.startsWith("ap_password "))request("/api/v1/wifi/ap/password",form({{"password",m_pending.mid(12)}}),true);
    else if(m_pending=="feed refresh")request("/api/v1/feeds/refresh",{},true);
    else if(m_pending.startsWith("feed search "))request("/api/v1/feeds/search",form({{"q",m_pending.mid(12)}}),true);
    else if(m_pending.startsWith("feed show "))request("/api/v1/feeds/show",form({{"id",m_pending.mid(10)}}),true);
    else if(m_pending.startsWith("font put "))request("/api/v1/font",form({{"data",m_pending.mid(9)}}),true);
    else if(m_pending.startsWith("art put ")) {
        const int space=m_pending.indexOf(' ',8),bar=m_pending.indexOf('|',space+1);
        if(space<0||bar<0){fail("Неверная картина",false);return;}
        request("/api/v1/art",form({{"slot",m_pending.mid(8,space-8)},{"name",m_pending.mid(space+1,bar-space-1)},{"data",m_pending.mid(bar+1)}}),true);
    } else if(m_pending.startsWith("art delete "))request("/api/v1/art/delete",form({{"slot",m_pending.mid(11)}}),true);
    else if(m_pending.startsWith("set ")) {
        const int space=m_pending.indexOf(' ',4);
        if(space<0) { fail("Неверная команда настройки",false); return; }
        request("/api/v1/settings",form({{m_pending.mid(4,space-4),m_pending.mid(space+1)}}),true);
    } else if(m_pending.startsWith("time ")) {
        const auto parts=m_pending.split(' ');
        if(parts.size()!=3) { fail("Неверная команда времени",false); return; }
        request("/api/v1/time",form({{"epoch",parts[1]},{"tz",parts[2]}}),true);
    } else if(m_pending=="save") request("/api/v1/save",{},true);
    else if(m_pending=="stop") request("/api/v1/stop",{},true);
    else if(m_pending=="wifi_connect") request("/api/v1/wifi/connect",{},true);
}

void WifiClock::request(const QString &path,const QByteArray &body,bool post) {
    QUrl url=m_base; url.setPath(path);
    QNetworkRequest request(url);
    request.setTransferTimeout(12000); // A verified TLS handshake may be in progress on the ESP8266.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    request.setRawHeader("X-BallClock-Client",m_client.toUtf8());
    if(post) request.setHeader(QNetworkRequest::ContentTypeHeader,"application/x-www-form-urlencoded");
    m_reply=post ? m_network.post(request,body) : m_network.get(request);
    auto *reply=m_reply;
    connect(reply,&QNetworkReply::finished,this,[this,reply]() { finished(reply); });
}

void WifiClock::installFirmware(const QByteArray &image) {
    if (!isReady() || isBusy() || image.size() < 4096 || image.size() > 1044724 ||
        quint8(image.at(0)) != 0xe9 || !image.endsWith(QByteArray::fromHex("00010000"))) {
        emit failure("Выберите подписанный файл BallClock OTA и дождитесь подключения.");
        return;
    }
    auto *form = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    QHttpPart part;
    part.setHeader(QNetworkRequest::ContentDispositionHeader,
                   "form-data; name=\"firmware\"; filename=\"ballclock.bin\"");
    part.setHeader(QNetworkRequest::ContentTypeHeader, "application/octet-stream");
    part.setBody(image);
    form->append(part);
    QNetworkRequest request(m_base.resolved(QUrl("/api/v1/update")));
    request.setRawHeader("X-BallClock-Client", m_client.toUtf8());
    request.setRawHeader("X-BallClock-Size", QByteArray::number(image.size()));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(120000);
    m_pending = "update";
    auto *reply = m_reply = m_network.post(request, form);
    form->setParent(reply);
    connect(reply, &QNetworkReply::uploadProgress, this, [this](qint64 sent, qint64 total) {
        if (total > 0) emit updateProgress(int(100 * sent / total));
    });
    connect(reply, &QNetworkReply::finished, this, [this,reply] { finished(reply); });
}

void WifiClock::finished(QNetworkReply *reply) {
    if(reply!=m_reply) { reply->deleteLater(); return; }
    m_reply=nullptr;
    const auto data=reply->readAll();
    const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const auto networkError=reply->error(); const QString error=reply->errorString();
    reply->deleteLater();
    const auto doc=QJsonDocument::fromJson(data);
    const auto json=doc.object();
    if(status<200 || status>=300 || networkError!=QNetworkReply::NoError) {
        const QString detail=json.value("error").toString();
        fail(QString("Wi-Fi: %1 (HTTP %2)").arg(detail.isEmpty()?error:detail).arg(status),status==0 || !m_ready);
        return;
    }
    const QString command=m_pending; m_pending.clear();
    if (command == "update") {
        if (!json.value("ok").toBool() || !json.value("rebooting").toBool()) {
            fail("Часы отклонили прошивку.", false);
            return;
        }
        close();
        emit rebooting();
        return;
    }
    if(command=="state" || command=="?") {
        if(!doc.isObject() || json.value("device").toString()!="ballclock" || json.value("api_version").toInt()!=1 ||
           !json.value("s").isObject() || !json.value("t").isObject()) {
            fail("Адрес не является совместимыми часами BallClock API v1. Проверьте IP и обновление прошивки.",true); return;
        }
        m_protocol=json.value("protocol").toInt();
        const bool wasReady=m_ready; m_ready=true;
        if(!wasReady) emit readyChanged(true);
        emit stateReceived(json);
    } else if(command=="frame") {
        const QByteArray hex=json.value("rgb").toString().toLatin1();bool valid=hex.size()==768;for(char c:hex)valid&=(c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F');
        if(!valid){fail("Некорректный кадр часов.",false);return;}emit frameReceived(QByteArray::fromHex(hex));
    } else {
        const bool requiresSave=command.startsWith("ap_password ") || command.startsWith("art ") || command.startsWith("font put ") || command=="save" || command=="stop" || command=="wifi_connect";
        if(!doc.isObject() || !json.value("ok").toBool() || (command=="pixels" && !json.value("displayed").toBool()) ||
           (requiresSave && !json.value("saved").toBool())) {
            fail("Часы не подтвердили запрос Wi-Fi.",false); return;
        }
        if(command=="pixels") emit pixelsAcknowledged(m_pixels);
    }
    if(m_queue.isEmpty()) emit completed(); else next();
}
