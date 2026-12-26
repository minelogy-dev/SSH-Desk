// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "config.h"
#include "preferences.h"

#include <QHash>

namespace {
// Keep the catalog, hover help and both search boxes on the same vocabulary.
// Host and Match are block headers. A profile may also contain newer extensions.
struct Entry {
    const char *name;
    const char *help;
};

constexpr Entry catalog[] = {
    {"AddKeysToAgent", QT_TRANSLATE_NOOP("Desk", "Add a private key to ssh-agent after loading it. A time limit or confirmation can be requested.")},
    {"AddressFamily", QT_TRANSLATE_NOOP("Desk", "Choose IPv4, IPv6 or either address family for the connection.")},
    {"BatchMode", QT_TRANSLATE_NOOP("Desk", "Disable interactive prompts for passwords and host key confirmation during unattended logins.")},
    {"BindAddress", QT_TRANSLATE_NOOP("Desk", "Choose the local source IP address for outgoing connections.")},
    {"BindInterface", QT_TRANSLATE_NOOP("Desk", "Choose the local network interface whose address SSH uses as the source.")},
    {"CanonicalDomains", QT_TRANSLATE_NOOP("Desk", "List domain suffixes to try when expanding a short host name.")},
    {"CanonicalizeFallbackLocal", QT_TRANSLATE_NOOP("Desk", "Allow normal local name resolution if none of the configured domain suffixes works.")},
    {"CanonicalizeHostname", QT_TRANSLATE_NOOP("Desk", "Expand short host names using the configured domains before checking matching rules again.")},
    {"CanonicalizeMaxDots", QT_TRANSLATE_NOOP("Desk", "Skip domain expansion for host names containing more than this number of dots.")},
    {"CanonicalizePermittedCNAMEs", QT_TRANSLATE_NOOP("Desk", "Specify which DNS aliases may be followed when resolving a canonical host name.")},
    {"CASignatureAlgorithms", QT_TRANSLATE_NOOP("Desk", "Select the signature algorithms accepted when checking certificates signed by a certificate authority.")},
    {"CertificateFile", QT_TRANSLATE_NOOP("Desk", "Load a user certificate from this path. The corresponding private key must also be available.")},
    {"ChallengeResponseAuthentication", QT_TRANSLATE_NOOP("Desk", "Older name for KbdInteractiveAuthentication. Controls keyboard-interactive login prompts.")},
    {"ChannelTimeout", QT_TRANSLATE_NOOP("Desk", "Close inactive channels after a time limit. Each channel type can have its own idle timeout.")},
    {"CheckHostIP", QT_TRANSLATE_NOOP("Desk", "Also check the server IP address against entries in known_hosts.")},
    {"Ciphers", QT_TRANSLATE_NOOP("Desk", "List the preferred encryption algorithms for traffic over the SSH connection.")},
    {"ClearAllForwardings", QT_TRANSLATE_NOOP("Desk", "Cancel all local, remote and dynamic port forwarding requests for this connection.")},
    {"Compression", QT_TRANSLATE_NOOP("Desk", "Compress traffic over the SSH connection to reduce bandwidth use.")},
    {"ConnectionAttempts", QT_TRANSLATE_NOOP("Desk", "Set how many times to attempt a connection before giving up.")},
    {"ConnectTimeout", QT_TRANSLATE_NOOP("Desk", "Set the connection timeout in seconds, including the initial SSH handshake and key exchange.")},
    {"ControlMaster", QT_TRANSLATE_NOOP("Desk", "Allow multiple SSH sessions to reuse one connection through a local control socket.")},
    {"ControlPath", QT_TRANSLATE_NOOP("Desk", "Set the local socket path used by sessions that share a connection.")},
    {"ControlPersist", QT_TRANSLATE_NOOP("Desk", "Keep the shared connection open in the background after the last session exits, optionally for a set time.")},
    {"DSAAuthentication", QT_TRANSLATE_NOOP("Desk", "Legacy alias for PubkeyAuthentication. Controls public key login.")},
    {"DynamicForward", QT_TRANSLATE_NOOP("Desk", "Start a local SOCKS proxy for dynamic port forwarding through the server.")},
    {"EnableEscapeCommandline", QT_TRANSLATE_NOOP("Desk", "Enable the interactive SSH command line reached with the escape character followed by C.")},
    {"EnableSSHKeysign", QT_TRANSLATE_NOOP("Desk", "Allow ssh-keysign for host-based authentication. OpenSSH reads this setting only in the system client config.")},
    {"EscapeChar", QT_TRANSLATE_NOOP("Desk", "Choose the escape character for commands in an interactive terminal session. The default is a tilde.")},
    {"ExitOnForwardFailure", QT_TRANSLATE_NOOP("Desk", "End the connection if SSH cannot set up a requested forwarding listener.")},
    {"FingerprintHash", QT_TRANSLATE_NOOP("Desk", "Choose how SSH displays key fingerprints, for example SHA256.")},
    {"ForkAfterAuthentication", QT_TRANSLATE_NOOP("Desk", "Move the SSH client to the background after login, before running the remote command.")},
    {"ForwardAgent", QT_TRANSLATE_NOOP("Desk", "Allow the remote host to request authentication through your local SSH agent. Use only on trusted hosts.")},
    {"ForwardX11", QT_TRANSLATE_NOOP("Desk", "Forward remote X11 graphical applications to your local display.")},
    {"ForwardX11Timeout", QT_TRANSLATE_NOOP("Desk", "Set how long new untrusted X11 connections are accepted after login.")},
    {"ForwardX11Trusted", QT_TRANSLATE_NOOP("Desk", "Give remote X11 clients trusted access to the local display. Enable only for trusted systems.")},
    {"GatewayPorts", QT_TRANSLATE_NOOP("Desk", "Allow other machines to reach locally forwarded ports by listening beyond the loopback interface.")},
    {"GlobalKnownHostsFile", QT_TRANSLATE_NOOP("Desk", "Specify system-wide files containing trusted host public keys.")},
    {"GSSAPIAuthentication", QT_TRANSLATE_NOOP("Desk", "Allow GSSAPI authentication, for example single sign-on with Kerberos.")},
    {"GSSAPIClientIdentity", QT_TRANSLATE_NOOP("Desk", "Select the client identity used for GSSAPI authentication on supported clients.")},
    {"GSSAPIDelegateCredentials", QT_TRANSLATE_NOOP("Desk", "Allow the server to use delegated GSSAPI credentials on your behalf.")},
    {"GSSAPIKexAlgorithms", QT_TRANSLATE_NOOP("Desk", "List algorithms offered for GSSAPI key exchange on supported clients.")},
    {"GSSAPIKeyExchange", QT_TRANSLATE_NOOP("Desk", "Allow GSSAPI to authenticate key exchange on clients that support this extension.")},
    {"GSSAPIRenewalForcesRekey", QT_TRANSLATE_NOOP("Desk", "Request a new key exchange after GSSAPI credentials are renewed on supported clients.")},
    {"GSSAPIServerIdentity", QT_TRANSLATE_NOOP("Desk", "Specify the expected server identity for GSSAPI instead of deriving it from the host name.")},
    {"GSSAPITrustDNS", QT_TRANSLATE_NOOP("Desk", "Allow supported GSSAPI clients to use DNS to determine the canonical server name.")},
    {"HashKnownHosts", QT_TRANSLATE_NOOP("Desk", "Hide host names and IP addresses in newly added known_hosts entries by storing hashes.")},
    {"HostbasedAcceptedAlgorithms", QT_TRANSLATE_NOOP("Desk", "List signature algorithms the client can use for host-based authentication.")},
    {"HostbasedAuthentication", QT_TRANSLATE_NOOP("Desk", "Allow login using the identity of the local machine and its user account.")},
    {"HostbasedKeyTypes", QT_TRANSLATE_NOOP("Desk", "Older name for HostbasedAcceptedAlgorithms, the signature list for host-based login.")},
    {"HostKeyAlgorithms", QT_TRANSLATE_NOOP("Desk", "Choose the preferred algorithms for authenticating the server with its host key.")},
    {"HostKeyAlias", QT_TRANSLATE_NOOP("Desk", "Look up and save the server host key under this alias in known_hosts.")},
    {"HostName", QT_TRANSLATE_NOOP("Desk", "Set the actual server address. Use a domain name or IP address behind the host alias.")},
    {"IdentitiesOnly", QT_TRANSLATE_NOOP("Desk", "Limit public key authentication to configured identities, even if the agent offers other keys.")},
    {"IdentityAgent", QT_TRANSLATE_NOOP("Desk", "Choose the SSH agent socket used for authentication. Use none to disable the agent.")},
    {"IdentityFile", QT_TRANSLATE_NOOP("Desk", "Select a private key file for login, or a public key backed by an agent. Repeat to try multiple keys in order.")},
    {"IgnoreUnknown", QT_TRANSLATE_NOOP("Desk", "Ignore unrecognized option names matching these patterns. Put this before the options it covers.")},
    {"Include", QT_TRANSLATE_NOOP("Desk", "Read additional configuration files here. Paths can contain wildcards.")},
    {"IPQoS", QT_TRANSLATE_NOOP("Desk", "Choose traffic priority markings for interactive and bulk network traffic.")},
    {"KbdInteractiveAuthentication", QT_TRANSLATE_NOOP("Desk", "Allow keyboard-interactive authentication, such as entering a one-time verification code.")},
    {"KbdInteractiveDevices", QT_TRANSLATE_NOOP("Desk", "List the authentication devices to try for keyboard-interactive login, in order.")},
    {"KeepAlive", QT_TRANSLATE_NOOP("Desk", "Legacy name for TCPKeepAlive. Controls operating system TCP keepalive probes.")},
    {"KexAlgorithms", QT_TRANSLATE_NOOP("Desk", "List preferred key exchange algorithms used to establish the session keys.")},
    {"KnownHostsCommand", QT_TRANSLATE_NOOP("Desk", "Run this local command to obtain additional trusted host keys for the server.")},
    {"LocalCommand", QT_TRANSLATE_NOOP("Desk", "Run a local command after connecting. Requires PermitLocalCommand.")},
    {"LocalForward", QT_TRANSLATE_NOOP("Desk", "Local port forwarding. Listen on the client and reach the destination through the SSH server.")},
    {"LogLevel", QT_TRANSLATE_NOOP("Desk", "Choose how much diagnostic information SSH prints, from silent output to detailed debug logs.")},
    {"LogVerbose", QT_TRANSLATE_NOOP("Desk", "Enable detailed debugging for selected source files, functions or line numbers.")},
    {"MACs", QT_TRANSLATE_NOOP("Desk", "List preferred message authentication algorithms for checking data integrity.")},
    {"NoHostAuthenticationForLocalhost", QT_TRANSLATE_NOOP("Desk", "Skip host key checks for localhost connections. This removes server identity verification for those connections.")},
    {"NumberOfPasswordPrompts", QT_TRANSLATE_NOOP("Desk", "Limit how many times SSH asks for a password before giving up.")},
    {"ObscureKeystrokeTiming", QT_TRANSLATE_NOOP("Desk", "Send interactive traffic at intervals to make individual keystroke timing less visible.")},
    {"PasswordAuthentication", QT_TRANSLATE_NOOP("Desk", "Allow the client to use a password to log in.")},
    {"PermitLocalCommand", QT_TRANSLATE_NOOP("Desk", "Allow SSH to run a LocalCommand on this computer after connecting.")},
    {"PermitRemoteOpen", QT_TRANSLATE_NOOP("Desk", "Restrict which destinations a remote dynamic SOCKS proxy can reach.")},
    {"PKCS11Provider", QT_TRANSLATE_NOOP("Desk", "Load a PKCS#11 library to use keys from a smart card or hardware token.")},
    {"Port", QT_TRANSLATE_NOOP("Desk", "Set the SSH server port number. The usual default is 22.")},
    {"PreferredAuthentications", QT_TRANSLATE_NOOP("Desk", "Set the order in which authentication methods are tried during login.")},
    {"ProxyCommand", QT_TRANSLATE_NOOP("Desk", "Run this command to carry the connection to the target server through a proxy.")},
    {"ProxyJump", QT_TRANSLATE_NOOP("Desk", "Connect through one or more jump hosts. Separate multiple bastion hosts with commas.")},
    {"ProxyUseFdpass", QT_TRANSLATE_NOOP("Desk", "Let ProxyCommand pass an already connected file descriptor to SSH.")},
    {"PubkeyAcceptedAlgorithms", QT_TRANSLATE_NOOP("Desk", "Select signature algorithms for public key authentication.")},
    {"PubkeyAcceptedKeyTypes", QT_TRANSLATE_NOOP("Desk", "Older name for PubkeyAcceptedAlgorithms, used for public key login signatures.")},
    {"PubkeyAuthentication", QT_TRANSLATE_NOOP("Desk", "Enable public key authentication using a private key or SSH agent.")},
    {"RefuseConnection", QT_TRANSLATE_NOOP("Desk", "Stop before connecting and display the given reason when this rule matches.")},
    {"RekeyLimit", QT_TRANSLATE_NOOP("Desk", "Request fresh session keys after a data limit or an optional time interval.")},
    {"RemoteCommand", QT_TRANSLATE_NOOP("Desk", "Run a command on the remote server after login instead of opening a shell.")},
    {"RemoteForward", QT_TRANSLATE_NOOP("Desk", "Remote port forwarding. Listen on the server and forward traffic through this client to a destination or SOCKS proxy.")},
    {"RequestTTY", QT_TRANSLATE_NOOP("Desk", "Choose when to allocate a remote pseudo-terminal for an interactive session or command.")},
    {"RequiredRSASize", QT_TRANSLATE_NOOP("Desk", "Set the minimum accepted RSA key length in bits for user and host authentication.")},
    {"RevokedHostKeys", QT_TRANSLATE_NOOP("Desk", "Specify a file listing revoked server host keys that SSH must reject.")},
    {"SecurityKeyProvider", QT_TRANSLATE_NOOP("Desk", "Choose the library used to communicate with FIDO hardware security keys.")},
    {"SendEnv", QT_TRANSLATE_NOOP("Desk", "Forward selected local environment variables by name. The server must accept them.")},
    {"ServerAliveCountMax", QT_TRANSLATE_NOOP("Desk", "Disconnect after this many SSH keepalive requests receive no reply from the server.")},
    {"ServerAliveInterval", QT_TRANSLATE_NOOP("Desk", "After this many idle seconds, send an SSH keepalive request through the encrypted connection. Zero disables it.")},
    {"SessionType", QT_TRANSLATE_NOOP("Desk", "Choose a normal shell or command, a subsystem, or no session for forwarding only.")},
    {"SetEnv", QT_TRANSLATE_NOOP("Desk", "Send explicit environment variable names and values to the server if it accepts them.")},
    {"SkeyAuthentication", QT_TRANSLATE_NOOP("Desk", "Legacy name for KbdInteractiveAuthentication, used for interactive login prompts.")},
    {"SmartcardDevice", QT_TRANSLATE_NOOP("Desk", "Legacy name for PKCS11Provider, the library used to access smart card keys.")},
    {"StdinNull", QT_TRANSLATE_NOOP("Desk", "Prevent the remote session from reading local standard input. Useful for background commands.")},
    {"StreamLocalBindMask", QT_TRANSLATE_NOOP("Desk", "Set the permission mask for Unix domain socket files created during forwarding.")},
    {"StreamLocalBindUnlink", QT_TRANSLATE_NOOP("Desk", "Remove an existing Unix socket file before binding a new forwarding listener at the same path.")},
    {"StrictHostKeyChecking", QT_TRANSLATE_NOOP("Desk", "Control how SSH handles unknown or changed server host keys. The yes setting requires a trusted key.")},
    {"SyslogFacility", QT_TRANSLATE_NOOP("Desk", "Select the system logging facility used when SSH writes to syslog.")},
    {"Tag", QT_TRANSLATE_NOOP("Desk", "Assign a tag that a later Match tagged rule can use to select the connection.")},
    {"TCPKeepAlive", QT_TRANSLATE_NOOP("Desk", "Use operating system TCP keepalive probes to detect broken connections.")},
    {"TISAuthentication", QT_TRANSLATE_NOOP("Desk", "Legacy name for KbdInteractiveAuthentication, which enables keyboard prompts.")},
    {"Tunnel", QT_TRANSLATE_NOOP("Desk", "Request a virtual network tunnel between client and server using point-to-point or Ethernet mode.")},
    {"TunnelDevice", QT_TRANSLATE_NOOP("Desk", "Select local and remote network device numbers for an SSH tunnel.")},
    {"UpdateHostKeys", QT_TRANSLATE_NOOP("Desk", "Learn additional server host keys after authentication to support host key rotation.")},
    {"UseKeychain", QT_TRANSLATE_NOOP("Desk", "On macOS, look up and store private key passphrases in Keychain.")},
    {"User", QT_TRANSLATE_NOOP("Desk", "Set the remote account name used to log in to the server.")},
    {"UserKnownHostsFile", QT_TRANSLATE_NOOP("Desk", "Specify the user files that store and verify known server host keys.")},
    {"VerifyHostKeyDNS", QT_TRANSLATE_NOOP("Desk", "Use SSHFP records in DNS to verify the server host key fingerprint.")},
    {"VersionAddendum", QT_TRANSLATE_NOOP("Desk", "Append custom text to the SSH client version string sent to the server.")},
    {"VisualHostKey", QT_TRANSLATE_NOOP("Desk", "Display a text-based picture of the host key fingerprint for visual comparison.")},
    {"WarnWeakCrypto", QT_TRANSLATE_NOOP("Desk", "Show warnings when the connection negotiates weak or discouraged cryptographic algorithms.")},
    {"XAuthLocation", QT_TRANSLATE_NOOP("Desk", "Set the path to the xauth program used for X11 display authentication.")},
};
}

const QStringList &Config::keywords()
{
    static const QStringList names = [] {
        QStringList out;
        for (const auto &entry : catalog) out << QString::fromLatin1(entry.name);
        return out;
    }();
    return names;
}

QString Config::description(const QString &key, bool english)
{
    static const auto help = [] {
        QHash<QString,const char *> index;
        for (const auto &entry : catalog)
            index.insert(QString::fromLatin1(entry.name).toLower(),entry.help);
        return index;
    }();
    const auto *message = help.value(key.toLower(),nullptr);
    if (!message) return Desk::tr("No built-in description. Check the client documentation for this option.");
    return english ? QString::fromUtf8(message) : Desk::tr(message);
}
