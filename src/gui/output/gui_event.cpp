#include "gui_event.h"

#include <QByteArray>
#include <QMap>
#include <QStringList>

namespace pingkk {
namespace gui {
namespace {

int hexValue(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    return -1;
}

ProbeOutcome parseOutcome(const QString& code) {
    if (code == "connected") return ProbeOutcome::Connected;
    if (code == "refused") return ProbeOutcome::ConnectionRefused;
    if (code == "timeout") return ProbeOutcome::TimedOut;
    if (code == "host_unreachable") return ProbeOutcome::HostUnreachable;
    if (code == "net_unreachable") return ProbeOutcome::NetworkUnreachable;
    if (code == "udp_responded") return ProbeOutcome::UdpResponded;
    if (code == "udp_port_unreachable") return ProbeOutcome::UdpPortUnreachable;
    if (code == "udp_open_filtered") return ProbeOutcome::UdpOpenOrFiltered;
    return ProbeOutcome::Error;
}

TcpHandshakeStage parseHandshakeStage(const QString& code) {
    if (code == "syn_failed") return TcpHandshakeStage::SynFailed;
    if (code == "syn_timeout") return TcpHandshakeStage::SynTimedOut;
    if (code == "syn_refused") return TcpHandshakeStage::SynRefused;
    if (code == "established") return TcpHandshakeStage::Established;
    return TcpHandshakeStage::None;
}

UdpProbeKind parseUdpKind(const QString& code) {
    if (code == "dns") return UdpProbeKind::Dns;
    if (code == "ntp") return UdpProbeKind::Ntp;
    if (code == "stun") return UdpProbeKind::Stun;
    if (code == "quic") return UdpProbeKind::Quic;
    return UdpProbeKind::Generic;
}

}  // namespace

QString decodeEventValue(const QString& encoded) {
    const QByteArray bytes = encoded.toUtf8();
    QByteArray decoded;
    decoded.reserve(bytes.size());
    for (int index = 0; index < bytes.size(); ++index) {
        if (bytes.at(index) == '%' && index + 2 < bytes.size()) {
            const int hi = hexValue(bytes.at(index + 1));
            const int lo = hexValue(bytes.at(index + 2));
            if (hi >= 0 && lo >= 0) {
                decoded.append(static_cast<char>((hi << 4) | lo));
                index += 2;
                continue;
            }
        }
        decoded.append(bytes.at(index));
    }
    return QString::fromUtf8(decoded);
}

bool parseGuiEventLine(const QString& rawLine, GuiEvent& event) {
    static const QString kPrefix = QStringLiteral("@@PINGKK_EVENT ");
    if (!rawLine.startsWith(kPrefix)) return false;

    event = GuiEvent();
    const QString payload = rawLine.mid(kPrefix.size()).trimmed();
    QMap<QString, QString> fields;
    const QStringList tokens = payload.split(' ');
    for (int index = 0; index < tokens.size(); ++index) {
        const QString& token = tokens.at(index);
        if (token.isEmpty()) continue;
        const int eq = token.indexOf('=');
        if (eq <= 0) continue;
        fields.insert(token.left(eq), decodeEventValue(token.mid(eq + 1)));
    }

    const QString type = fields.value("type");
    if (type == "target") {
        event.type = GuiEventType::Target;
        event.host = fields.value("host");
        event.ip = fields.value("ip");
        event.localIp = fields.value("local");
        return true;
    }
    if (type == "ping") {
        event.type = GuiEventType::Ping;
        event.sequence = fields.value("seq").toInt();
        event.ip = fields.value("ip");
        event.reachable = fields.value("ok") == "1";
        event.definitive = true;
        event.rttMs = fields.value("rtt").toLong();
        event.ttl = fields.value("ttl", "-1").toInt();
        event.message = fields.value("msg");
        return true;
    }
    if (type == "probe_start") {
        event.type = GuiEventType::ProbeStart;
        event.protocol = fields.value("proto") == "udp" ? Protocol::Udp : Protocol::Tcp;
        event.ip = fields.value("ip");
        event.port = static_cast<unsigned short>(fields.value("port").toUInt());
        event.localIp = fields.value("local");
        event.udpProbeKind = parseUdpKind(fields.value("udp_kind"));
        return true;
    }
    if (type == "probe") {
        event.type = GuiEventType::ProbeResult;
        event.protocol = fields.value("proto") == "udp" ? Protocol::Udp : Protocol::Tcp;
        event.ip = fields.value("ip");
        event.port = static_cast<unsigned short>(fields.value("port").toUInt());
        event.localIp = fields.value("local");
        event.reachable = fields.value("ok") == "1";
        event.definitive = fields.value("def", "1") == "1";
        event.outcome = parseOutcome(fields.value("outcome"));
        event.handshakeStage = parseHandshakeStage(fields.value("stage"));
        event.udpProbeKind = parseUdpKind(fields.value("udp_kind"));
        event.attempts = fields.value("attempts", "1").toInt();
        event.rttMs = fields.value("rtt").toLong();
        event.message = fields.value("msg");
        return true;
    }
    return false;
}

}  // namespace gui
}  // namespace pingkk
