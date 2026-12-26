// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "values.h"
#include "preferences.h"
#include "config.h"

#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <limits>

namespace ValueRules {
QString Choice::display() const
{
    return Desk::tr("%1 (%2)").arg(label,raw);
}

int Rule::indexOf(const QString &raw) const
{
    auto v = Config::identityPath(raw);
    if (!v.compare("true",Qt::CaseInsensitive)) v = "yes";
    if (!v.compare("false",Qt::CaseInsensitive)) v = "no";
    for (int i = 0; i < choices.size(); ++i)
        if (!choices[i].raw.compare(v,Qt::CaseInsensitive)) return i;
    return -1;
}

QString Rule::digitPattern() const
{
    if (form == Mask) return "[0-7]*";
    if (form == Port || form == Count || form == Attempts || form == Bits) return "[0-9]*";
    return {};
}

Rule forKey(const QString &key)
{
    const auto k = key.toLower();
    static const QSet<QString> flags = {
        "batchmode","canonicalizefallbacklocal","challengeresponseauthentication","checkhostip",
        "clearallforwardings","compression","dsaauthentication","enableescapecommandline",
        "enablesshkeysign","exitonforwardfailure","forkafterauthentication","forwardx11",
        "forwardx11trusted","gatewayports","gssapiauthentication","gssapidelegatecredentials",
        "gssapikeyexchange","gssapirenewalforcesrekey","gssapitrustdns","hashknownhosts",
        "hostbasedauthentication","identitiesonly","kbdinteractiveauthentication","keepalive",
        "nohostauthenticationforlocalhost","passwordauthentication","permitlocalcommand",
        "proxyusefdpass","skeyauthentication","stdinnull","streamlocalbindunlink",
        "tisauthentication","usekeychain","visualhostkey"
    };
    auto yes = [] { return Choice{"yes",Desk::tr("Enable")}; };
    auto no = [] { return Choice{"no",Desk::tr("Disable")}; };
    auto ask = [] { return Choice{"ask",Desk::tr("Ask first")}; };
    auto none = [] { return Choice{"none",Desk::tr("Disable")}; };
    if (flags.contains(k)) return {Fixed,{}, {yes(),no()}};
    if (k == "addressfamily") return {Fixed,{},{
        {"any",Desk::tr("IPv4 or IPv6")},{"inet",Desk::tr("IPv4 only")},{"inet6",Desk::tr("IPv6 only")}}};
    if (k == "stricthostkeychecking") return {Fixed,{},{
        {"yes",Desk::tr("Require a known host key")},
        {"ask",Desk::tr("Ask about new host keys")},
        {"accept-new",Desk::tr("Accept new keys, reject changes")},
        {"no",Desk::tr("Allow changed keys with restrictions")},
        {"off",Desk::tr("Same as no")}}};
    if (k == "controlmaster") return {Fixed,{},{
        {"no",Desk::tr("Use an existing master only")},
        {"yes",Desk::tr("Start a master connection")},
        {"ask",Desk::tr("Start a master and confirm sharing")},
        {"auto",Desk::tr("Reuse or start a master")},
        {"autoask",Desk::tr("Automatic with confirmation")}}};
    if (k == "requesttty") return {Fixed,{},{
        {"auto",Desk::tr("For login sessions")},
        {"yes",Desk::tr("When input is a terminal")},
        {"no",Desk::tr("Never request a terminal")},
        {"force",Desk::tr("Always request a terminal")}}};
    if (k == "sessiontype") return {Fixed,{},{
        {"default",Desk::tr("Shell or command")},{"none",Desk::tr("No remote session")},
        {"subsystem",Desk::tr("Run a subsystem")}}};
    if (k == "loglevel") return {Fixed,{},{
        {"QUIET",Desk::tr("Silent")},{"FATAL",Desk::tr("Fatal errors")},{"ERROR",Desk::tr("Errors")},
        {"INFO",Desk::tr("Information")},{"VERBOSE",Desk::tr("Detailed logs")},
        {"DEBUG",Desk::tr("Debug logging")},{"DEBUG1",Desk::tr("Debug level 1")},
        {"DEBUG2",Desk::tr("Debug level 2")},{"DEBUG3",Desk::tr("Debug level 3")}}};
    if (k == "syslogfacility") {
        Rule rule{Fixed,{},{{"DAEMON",Desk::tr("System services")},{"USER",Desk::tr("User messages")},
                            {"AUTH",Desk::tr("Authentication")}}};
        for (int i = 0; i < 8; ++i)
            rule.choices.append(Choice{QString("LOCAL%1").arg(i),Desk::tr("Local facility %1").arg(i)});
        return rule;
    }
    if (k == "canonicalizehostname") return {Fixed,{},{
        {"yes",Desk::tr("Direct connections only")},no(),
        {"always",Desk::tr("Also for proxied connections")}}};
    if (k == "updatehostkeys" || k == "verifyhostkeydns") return {Fixed,{}, {yes(),no(),ask()}};
    if (k == "pubkeyauthentication") return {Fixed,{}, {yes(),no(),
        {"unbound",Desk::tr("Unbound signatures only")},
        {"host-bound",Desk::tr("Enable host-bound signatures")}}};
    if (k == "tunnel") return {Fixed,{}, {yes(),no(),
        {"point-to-point",Desk::tr("Point-to-point tunnel")},{"ethernet",Desk::tr("Ethernet tunnel")}}};
    if (k == "fingerprinthash") return {Fixed,{},{
        {"sha256",Desk::tr("SHA-256 fingerprint")},{"md5",Desk::tr("Legacy MD5 fingerprint")}}};
    if (k == "warnweakcrypto") return {Fixed,{}, {yes(),no(),
        {"no-pq-kex",Desk::tr("Skip the post-quantum warning")}}};
    if (k == "tcpkeepalive") return {Fixed,{}, {yes(),no(),
        {"transport",Desk::tr("SSH connection only")},{"all",Desk::tr("All TCP connections")}}};

    if (k == "host") return {Patterns,"dev-server / *.example.org"};
    if (k == "match") return {Criteria,"host *.example.org user deploy"};
    if (k == "port") return {Port,Desk::tr("Port from 1 to 65535")};
    if (k == "connectionattempts") return {Attempts,Desk::tr("Positive integer")};
    if (k == "requiredrsasize") return {Bits,Desk::tr("At least 1024 bits")};
    if (k == "canonicalizemaxdots" || k == "serveralivecountmax" || k == "numberofpasswordprompts")
        return {Count,Desk::tr("Integer of 0 or more")};
    if (k == "streamlocalbindmask") return {Mask,Desk::tr("Octal mask, e.g. 0177")};
    if (k == "hostname" || k == "bindaddress") return {Address,Desk::tr("Host name, IPv4 or IPv6")};
    if (k == "proxyjump") return {Jump,"user@gateway:22,host", {none()}};
    if (k == "serveraliveinterval" || k == "connecttimeout" || k == "forwardx11timeout")
        return {Duration,Desk::tr("Seconds or a duration, e.g. 30, 5m, 1h30m"),{{"none",k == "serveraliveinterval" ? Desk::tr("Disable") : Desk::tr("No time limit")}}};
    if (k == "addkeystoagent") return {AddKey,"yes / no / ask / confirm / 1h / confirm 1h",
        {yes(),no(),ask(),{"confirm",Desk::tr("Confirm each use")}}};
    if (k == "controlpersist") return {Persist,"yes / no / 10m",{yes(),no()}};
    if (k == "obscurekeystroketiming") return {Timing,"yes / no / interval:80",{yes(),no()}};
    if (k == "forwardagent") return {Agent,"yes / no / $SSH_AUTH_SOCK / /tmp/agent.sock",{yes(),no()}};
    if (k == "localforward") return {Forward,"127.0.0.1:8080 localhost:80"};
    if (k == "remoteforward") return {RemoteForward,"9000 localhost:3000"};
    if (k == "dynamicforward") return {DynamicForward,"127.0.0.1:1080"};
    if (k == "permitremoteopen") return {Permit,"host:443 [::1]:80",{{"any",Desk::tr("Allow all destinations")},none()}};
    if (k == "tunneldevice") return {Device,"any / 0 / 0:1 / any:1",{{"any",Desk::tr("Any available device")}}};
    if (k == "escapechar") return {Escape,"~ / ^A / none",{none()}};
    if (k == "rekeylimit") return {Rekey,"default / 512M / 1G 1h",{{"default",Desk::tr("Client default")}}};
    if (k == "channeltimeout") return {Timeout,"session=10m direct-tcpip=1h",{none()}};
    if (k == "ipqos") {
        Rule rule{QoS,"af21 cs1 / 0–255",{{"none",Desk::tr("System default")},
            {"ef",Desk::tr("Expedited forwarding")},{"le",Desk::tr("Lower effort")}}};
        for (int i = 0; i < 8; ++i)
            rule.choices.append(Choice{QString("cs%1").arg(i),Desk::tr("Class selector %1").arg(i)});
        for (int i = 1; i <= 4; ++i)
            for (int j = 1; j <= 3; ++j)
                rule.choices.append(Choice{QString("af%1%2").arg(i).arg(j),Desk::tr("Assured forwarding %1, drop priority %2").arg(i).arg(j)});
        return rule;
    }
    if (k == "setenv") return {Environment,"LANG=en_US.UTF-8 TZ=UTC"};
    if (k == "sendenv") return {Send,"LANG LC_*"};
    if (k == "canonicaldomains") return {Domains,"example.com example.org",{none()}};
    if (k == "canonicalizepermittedcnames") return {Cnames,"*.example.org:*.example.com",{none()}};
    if (k == "preferredauthentications") return {CommaList,"publickey,keyboard-interactive,password",
        {{"publickey",Desk::tr("Public key")},{"keyboard-interactive",Desk::tr("Keyboard interactive")},
         {"password",Desk::tr("Password")},{"hostbased",Desk::tr("Host based")},{"gssapi-with-mic",Desk::tr("GSSAPI authentication")}}};
    if (k == "kbdinteractivedevices") return {CommaList,"pam,bsdauth"};
    if (k == "ignoreunknown") return {CommaList,"UseKeychain,Vendor*"};
    if (k == "logverbose") return {CommaList,"*:kex_exchange_identification():*"};
    if (k.endsWith("algorithms") || k == "ciphers" || k == "macs" || k == "hostbasedkeytypes" || k == "pubkeyacceptedkeytypes")
        return {CommaList,Desk::tr("Comma-separated names, optional leading +, - or ^")};
    if (k == "user") return {User,Desk::tr("Login name, e.g. deploy")};
    if (k == "identityfile") return {Text,"~/.ssh/id_ed25519",{none()}};
    if (k == "identityagent") return {Single,"$SSH_AUTH_SOCK", {none(),{"SSH_AUTH_SOCK",Desk::tr("Use the agent environment variable")}}};
    if (k == "bindinterface") return {Single,"eth0"};
    if (k == "tag") return {Single,"office"};
    if (k == "hostkeyalias") return {Single,"server.example.com"};
    if (k == "controlpath") return {Single,"~/.ssh/cm-%C",{none()}};
    if (k == "certificatefile") return {Single,"~/.ssh/id_ed25519-cert.pub",{none()}};
    if (k == "revokedhostkeys") return {Single,"~/.ssh/revoked_keys",{none()}};
    if (k == "pkcs11provider" || k == "smartcarddevice" || k == "securitykeyprovider" || k == "xauthlocation")
        return {Single,Desk::tr("File path, quote paths containing spaces"),{none()}};
    if (k == "userknownhostsfile" || k == "globalknownhostsfile")
        return {Text,Desk::tr("Space-separated file paths"),{none()}};
    if (k == "include") return {Text,"~/.ssh/config.d/*.conf"};
    if (k == "proxycommand" || k == "knownhostscommand" || k == "localcommand" || k == "remotecommand")
        return {Text,Desk::tr("Command and arguments"),{none()}};
    if (k == "gssapiclientidentity" || k == "gssapiserveridentity") return {Single,"name@REALM"};
    if (k == "versionaddendum") return {Text,{}, {none()}};
    if (k == "refuseconnection")
        return {Single,Desk::tr("Quote text containing spaces")};
    return {};
}

namespace {
constexpr int maxInteger = std::numeric_limits<int>::max();

bool number(const QString &s, int min = 0, int max = maxInteger)
{
    if (s.isEmpty()) return false;
    int result = 0;
    for (const auto c : s) {
        const int digit = c.unicode() - '0';
        if (digit < 0 || digit > 9 || result > (max - digit) / 10) return false;
        result = result * 10 + digit;
    }
    return result >= min;
}

// Only inspect syntax. Never resolve names, expand commands or read SSH files.
bool address(QString host)
{
    if (host.contains(':')) {
        const auto percent = host.indexOf('%');
        if (percent >= 0) {
            static const QRegularExpression scope("^[a-zA-Z0-9_.-]+$");
            if (!scope.match(host.mid(percent+1)).hasMatch()) return false;
            host.truncate(percent);
        }
        if (host.size() > 45 || host.contains('[') || host.contains(']')) return false;
        QUrl url;
        url.setHost("[" + host + "]",QUrl::StrictMode);
        return url.isValid() && !url.host().isEmpty();
    }
    if (host.endsWith('.')) host.chop(1);
    if (host.isEmpty() || host.size() > 253) return false;
    const auto parts = host.split('.');
    static const QRegularExpression numeric("^[0-9.]+$");
    const bool ipv4 = parts.size() > 1 && numeric.match(host).hasMatch();
    if (ipv4 && parts.size() != 4) return false;
    for (const auto &part : parts) {
        if (part.isEmpty() || part.size() > 63 || part.front() == '-' || part.back() == '-') return false;
        if (ipv4 && (part.size() > 3 || !number(part,0,255))) return false;
        for (const auto c : part)
            if (!c.isLetterOrNumber() && c != '_' && c != '-') return false;
    }
    return true;
}

bool duration(const QString &s)
{
    // OpenSSH accepts e.g. 1h30m and treats an unqualified final number as seconds.
    if (s.isEmpty()) return false;
    qint64 total = 0, next = 0;
    bool haveDigits = false;
    for (auto c : s) {
        if (c >= '0' && c <= '9') {
            haveDigits = true;
            next = next * 10 + (c.unicode() - '0');
            if (next > maxInteger) return false;
            continue;
        }
        if (!haveDigits) return false;
        const auto unit = QStringLiteral("smhdw").indexOf(c.toLower());
        if (unit < 0) return false;
        static constexpr int seconds[] = {1,60,3600,86400,604800};
        total += next * seconds[unit];
        if (total > maxInteger) return false;
        haveDigits = false;
        next = 0;
    }
    return total + next <= maxInteger;
}

// Split SSH arguments for validation without touching the actual line.
QStringList words(const QString &input)
{
    QStringList items;
    QString word;
    QChar quote;
    bool escaping = false;
    for (const auto c : input) {
        if (escaping) { word += c; escaping = false; }
        else if (c == '\\') escaping = true;
        else if (!quote.isNull()) {
            if (c == quote) quote = {};
            else word += c;
        } else if (c == '"' || c == '\'') quote = c;
        else if (c.isSpace()) {
            if (!word.isEmpty()) { items << word; word.clear(); }
        } else word += c;
    }
    if (!quote.isNull()) return {};
    if (escaping) word += '\\';
    if (!word.isEmpty()) items << word;
    return items;
}

enum Endpoint { JumpHost, Listener, RemoteListener, Target, Permitted };
bool endpoint(QString arg, Endpoint type)
{
    const bool listening = type == Listener || type == RemoteListener;
    if (type == JumpHost) {
        if (arg.startsWith("ssh://",Qt::CaseInsensitive)) {
            arg.remove(0,6);
            if (arg.endsWith('/')) arg.chop(1);
        }
        const auto at = arg.lastIndexOf('@');
        if (at != -1) {
            static const QRegularExpression user(R"(^[^\s@/:]+$)");
            if (!user.match(arg.left(at)).hasMatch()) return false;
            arg.remove(0,at+1);
        }
    } else if (type != Permitted && arg.contains('/')) {
        return !arg.contains("://"); // Unix domain socket, not a URL
    }
    QString host, port;
    bool hasPort = false;
    if (arg.startsWith('[')) {
        const auto close = arg.indexOf(']');
        if (close < 2) return false;
        host = arg.mid(1,close-1);
        if (arg.size() > close+1) {
            if (arg.at(close+1) != ':') return false;
            hasPort = true;
            port = arg.mid(close+2);
        }
    } else if (arg.contains(':')) {
        const auto colon = arg.indexOf(':');
        host = arg.left(colon);
        hasPort = true;
        port = arg.mid(colon+1);
    } else if (listening) {
        hasPort = true;
        port = arg;
    } else host = arg;
    if (!(listening && (host.isEmpty() || host == "*")) && !(type == Permitted && host == "*")
        && !address(host)) return false;
    if (!hasPort) return type == JumpHost;
    return (type == Permitted && port == "*") || (type != Permitted && port == "%p")
        || number(port,type == RemoteListener ? 0 : 1,65535);
}

bool validQoS(const QString &s)
{
    static const QRegularExpression names("^(?:af[1-4][1-3]|cs[0-7]|ef|le|none|lowdelay|throughput|reliability)$");
    if (names.match(s).hasMatch()) return true;
    bool ok = false;
    const auto dscp = s.toUInt(&ok,0);
    return ok && dscp <= 255;
}

bool rekeySize(const QString &s)
{
    if (s == "default") return true;
    static const QRegularExpression pattern(R"(^([0-9]+(?:\.[0-9]+)?)([BKMGTPE]?)$)");
    const auto m = pattern.match(s.toUpper());
    if (!m.hasMatch()) return false;
    auto size = m.captured(1).toDouble();
    for (auto n = QStringLiteral("BKMGTPE").indexOf(m.captured(2)); n > 0; --n) size *= 1024;
    return size == 0 || (size >= 16 && size < 9223372036854775808.0);
}
}

bool destination(const QString &login)
{
    static const QRegularExpression syntax(R"(^(?:[A-Za-z0-9_.][A-Za-z0-9_.-]*@)?([a-zA-Z0-9_.:-]+)\z)");
    const auto m = syntax.match(login);
    return m.hasMatch() && address(m.captured(1));
}

Login splitLogin(QString text)
{
    text = text.trimmed();
    if (text.startsWith("ssh://",Qt::CaseInsensitive)) {
        text.remove(0,6);
        if (text.endsWith('/')) text.chop(1);
    }
    Login out;
    const auto at = text.indexOf('@');
    if (at >= 0) {
        out.user = text.left(at);
        if (!Config::simpleAlias(out.user)) return {};
        text.remove(0,at+1);
    }
    if (text.startsWith('[')) {
        const auto end = text.indexOf(']');
        if (end <= 1 || (end+1 < text.size() && text.at(end+1) != ':')) return {};
        out.host = text.mid(1,end-1);
        text.remove(0,end+1);
    } else if (text.count(':') == 1) {
        out.host = text.section(':',0,0);
        text.remove(0,out.host.size());
    } else {
        out.host = text;
        text.clear();
    }
    if (!text.isEmpty()) {
        out.port = text.mid(1);
        if (!number(out.port,1,65535)) return {};
    }
    if (!address(out.host)) return {};
    return out;
}

// Keep the exact spelling of each unchanged criterion. In particular, switching
// between the form and the text view must not rewrite a quoted shell command.
const QStringList &matchTypes()
{
    static const QStringList types{"host","user","originalhost","localuser","localnetwork",
        "tagged","command","sessiontype","version","exec","canonical","final","all"};
    return types;
}

bool needsArgument(const QString &type)
{
    return type != "all" && type != "canonical" && type != "final";
}

QString Criterion::text() const
{
    if (!original.isEmpty()) return original;
    QString result = (negated ? "!" : "") + type;
    if (!needsArgument(type)) return result;
    auto value = argument;
    static const QRegularExpression quote(R"([\s#'"\\])");
    if (value.isEmpty() || quote.match(value).hasMatch()) {
        value.replace('\\',"\\\\");
        value.replace('"',"\\\"");
        value = '"' + value + '"';
    }
    return result + " " + value;
}

QString Criterion::problem() const
{
    if (!needsArgument(type)) return {};
    if (argument.isEmpty() && type != "command" && type != "tagged")
        return Desk::tr("Add a value after %1.").arg(type);
    if (type == "localnetwork") {
        for (const auto &net : argument.split(',')) {
            const auto ip = net.section('/',0,0);
            const bool v6 = ip.contains(':');
            static const QRegularExpression v4("^[0-9]+(?:[.][0-9]+){3}$");
            if ((!v6 && !v4.match(ip).hasMatch()) || !address(ip) || net.count('/') > 1 ||
                (net.contains('/') && !number(net.section('/',1),0,v6 ? 128 : 32)))
                return Desk::tr("Use an IP network such as 192.168.1.0/24 or 2001:db8::/32.");
        }
    }
    if (type != "exec" && type != "command" && !argument.isEmpty()) {
        for (const auto &pattern : argument.split(',')) {
            if (pattern.trimmed().isEmpty() || pattern == "!" || pattern != pattern.trimmed())
                return Desk::tr("Separate patterns with commas. Remove any spaces around the commas.");
        }
    }
    return {};
}

MatchRule parseMatch(const QString &text)
{
    MatchRule rule;
    int pos = 0;
    auto spaces = [&] { while (pos < text.size() && text[pos].isSpace()) ++pos; };
    auto token = [&] {
        QString part;
        QChar quote;
        while (pos < text.size()) {
            auto c = text.at(pos);
            if (quote.isNull() && c.isSpace()) break;
            ++pos;
            if (c == '\\' && pos < text.size()) {
                const auto next = text.at(pos);
                if (next == '"' || next == '\'' || next == '\\' || next.isSpace() || next == '#') {
                    part += next;
                    ++pos;
                    continue;
                }
            }
            if (!quote.isNull() && c == quote) { quote = {}; continue; }
            if (quote.isNull() && (c == '"' || c == '\'')) { quote = c; continue; }
            part += c;
        }
        if (!quote.isNull()) {
            rule.problem = Desk::tr("Close the quotation mark.");
            rule.supported = false;
        }
        return part;
    };
    spaces();
    if (pos == text.size()) rule.problem = Desk::tr("Add at least one condition.");
    while (pos < text.size()) {
        const int begin = pos;
        auto key = token();
        Criterion term;
        if (key.startsWith('!')) { term.negated = true; key.remove(0,1); }
        const auto eq = key.indexOf('=');
        term.type = key.left(eq).toLower();
        if (!matchTypes().contains(term.type)) {
            rule.supported = false;
            if (term.type == "match")
                rule.problem = Desk::tr("Enter the conditions without the leading Match.");
            return rule;
        }
        if (term.type == "all" && (rule.terms.size() > 1 || (!rule.terms.isEmpty() &&
            rule.terms.first().type != "final" && rule.terms.first().type != "canonical")))
            rule.problem = Desk::tr("Use all alone, or after final or canonical.");
        if (needsArgument(term.type)) {
            if (eq >= 0) term.argument = key.mid(eq+1);
            else {
                spaces();
                if (pos == text.size()) {
                    rule.problem = Desk::tr("Add a value after %1.").arg(term.type);
                    // When another row is added, never consume its keyword as this argument.
                    rule.terms.append(term);
                    return rule;
                }
                term.argument = token();
            }
        } else if (eq >= 0) {
            rule.supported = false;
            rule.problem = Desk::tr("%1 takes no value.").arg(term.type);
        }
        term.original = text.mid(begin,pos-begin);
        if (rule.problem.isEmpty()) rule.problem = term.problem();
        rule.terms.append(term);
        spaces();
        if (term.type == "all" && pos < text.size())
            rule.problem = Desk::tr("Use all alone, or after final or canonical.");
    }
    return rule;
}

QString Rule::error(const QString &value) const
{
    const auto input = value.trimmed();
    if (form == Criteria && input.isEmpty()) return Desk::tr("Add at least one condition.");
    if (input.isEmpty() || input.contains('\n') || input.contains('\r') || input.contains(QChar::Null))
        return Desk::tr("Enter a single-line value.");
    if (form == Text || (!choices.isEmpty() && indexOf(input) >= 0)) return {};
    auto v = Config::identityPath(input);
    switch (form) {
    case Fixed:
        return Desk::tr("Choose a value from the list.");
    case Port:
        if (!number(v,1,65535)) return Desk::tr("Enter a port from 1 to 65535.");
        break;
    case Attempts: case Count: case Bits: {
        const int min = form == Bits ? 1024 : form == Attempts ? 1 : 0;
        if (!number(v,min)) return Desk::tr("Enter an integer from %1 to %2.").arg(min).arg(maxInteger);
        break;
    }
    case Mask: {
        static const QRegularExpression mask("^[0-7]+$");
        bool ok = false;
        if (!mask.match(v).hasMatch() || v.toUInt(&ok,8) > 0777 || !ok)
            return Desk::tr("Use octal digits 0–7, up to 0777.");
        break;
    }
    case Address:
        if (!address(v.replace("%%","%").replace("%h","host")))
            return Desk::tr("Enter a host name, IPv4 or IPv6 address without a port.");
        break;
    case Jump:
        v.replace("%h","host").replace("%n","host").replace("%r","user").replace("%%","%");
        for (const auto &jump : v.split(','))
            if (!endpoint(jump,JumpHost)) return Desk::tr("Use [user@]host[:port], e.g. alice@[::1]:22. Separate hops with commas.");
        break;
    case Duration: case Persist: case AddKey:
        if (form == AddKey && v.startsWith("confirm ")) v = v.mid(8).trimmed();
        if (!duration(v)) return Desk::tr("Enter seconds or a duration such as 30s, 5m or 1h30m.");
        break;
    case Timing:
        if (!v.startsWith("interval:") || !number(v.mid(9),1,1000))
            return Desk::tr("Use yes, no or interval:1–1000 (milliseconds).");
        break;
    case Agent:
        if (words(input).size() != 1 || v == "$")
            return Desk::tr("Use yes, no, a socket path or $VARIABLE.");
        break;
    case Forward: case RemoteForward: case DynamicForward: {
        auto args = words(input);
        for (auto &arg : args) arg.replace("%h","host").replace("%n","host").replace("%%","%");
        if (args.isEmpty() || args.size() > 2 || (form == Forward && args.size() != 2)
            || (form == DynamicForward && (args.size() > 1 || args.first().contains('/')))
            || !endpoint(args.first(),form == RemoteForward ? RemoteListener : Listener)
            || (args.size() == 2 && !endpoint(args.last(),Target)))
            return Desk::tr("Check addresses and ports. Example: %1").arg(hint);
        break;
    }
    case Permit: {
        const auto args = words(input);
        if (args.isEmpty()) return hint;
        for (const auto &arg : args)
            if (!endpoint(arg,Permitted)) return Desk::tr("Use host:port pairs separated by spaces, any or none.");
        break;
    }
    case Device: {
        const auto ids = v.split(':');
        bool valid = ids.size() <= 2;
        for (const auto &id : ids) valid &= id == "any" || number(id,0,2147483645);
        if (!valid) return Desk::tr("Use a number or any per device, e.g. 0:any.");
        break;
    }
    case Escape:
        if (!(v.size() == 1 && v.at(0).unicode() < 128)
            && !(v.size() == 2 && v.at(0) == '^' && v.at(1).toUpper() >= '@' && v.at(1).toUpper() <= '_'))
            return Desk::tr("Use one ASCII character, a control code like ^A, or none.");
        break;
    case Rekey: {
        const auto args = words(input);
        if (args.isEmpty() || args.size() > 2 || !rekeySize(args.first())
            || (args.size() == 2 && args.last() != "none" && !duration(args.last())))
            return Desk::tr("Enter a data limit and optional time, e.g. 1G 1h.");
        break;
    }
    case Timeout: {
        const auto args = words(input);
        if (args.isEmpty()) return hint;
        for (const auto &arg : args) {
            const auto pos = arg.indexOf('=');
            if (pos <= 0 || !duration(arg.mid(pos+1)))
                return Desk::tr("Use type=duration pairs, e.g. session=10m global=1h.");
        }
        break;
    }
    case QoS: {
        const auto args = words(input.toLower());
        if (args.isEmpty() || args.size() > 2 || !validQoS(args.first()) || !validQoS(args.last()))
            return Desk::tr("Use one or two traffic classes or numbers from 0 to 255.");
        break;
    }
    case Environment: case Send: case Domains: case Cnames: {
        const auto args = words(input);
        if (args.isEmpty()) return hint;
        for (const auto &arg : args) {
            if (form == Environment && arg.indexOf('=') < 1)
                return Desk::tr("Use NAME=value pairs separated by spaces.");
            if (form == Send && arg.contains('=')) return Desk::tr("Enter variable names only, e.g. LANG LC_*.");
            if (form == Domains && (!address(arg) || arg.contains(':') || arg == "none"))
                return Desk::tr("Use domain names separated by spaces.");
            if (form == Cnames && arg != "*" && (arg.count(':') != 1 || arg.endsWith(':') || arg.startsWith(':')))
                return Desk::tr("Use source:target patterns, e.g. %1").arg(hint);
        }
        break;
    }
    case CommaList: {
        static const QRegularExpression list(R"(^[^\s,]+(?:,[^\s,]+)*$)");
        if (!list.match(v).hasMatch() || v == "+" || v == "-" || v == "^")
            return Desk::tr("Separate nonempty entries with commas, without spaces.");
        break;
    }
    case Criteria:
        return parseMatch(input).problem;
    case Patterns: {
        const auto args = words(input);
        if (args.isEmpty()) return Desk::tr("Complete the pattern and close any quotes.");
        for (const auto &pattern : args)
            if (pattern == "!" || pattern.contains(' '))
                return Desk::tr("Separate host aliases and patterns with spaces.");
        break;
    }
    case Single: case User:
        if (words(input).size() != 1)
            return Desk::tr("Enter one value. Quote it if it contains spaces.");
        break;
    case Text: break;
    }
    return {};
}
}
