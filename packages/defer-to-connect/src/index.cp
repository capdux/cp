// Source: npm/defer-to-connect@2.0.1 (https://github.com/szmarczak/defer-to-connect, MIT) | Upstream LOC: 47 -> CP LOC: 56 (119.1%)
// Defer connect, secureConnect, and close listeners until a socket is connected or destroyed.

pub struct Listeners {
    pub connect: (*const fn ())? = null;
    pub secure_connect: (*const fn ())? = null;
    pub close: (*const fn (bool))? = null;
}

pub struct SocketState {
    pub writable: bool = false;
    pub connecting: bool = false;
    pub destroyed: bool = false;
    pub had_error: bool = false;
    pub encrypted: bool = false;
    pub authorized: bool = false;
    pub has_auth_error: bool = false;
    pub pending_connect: (*const fn ())? = null;
    pub pending_secure_connect: (*const fn ())? = null;
    pub pending_close: (*const fn (bool))? = null;

    pub fn emitConnect(*_) {
        _.connecting = false;
        _.writable = true;
        if (cb := _.pending_connect) { _.pending_connect = null; cb(); }
    }

    pub fn emitSecureConnect(*_) {
        _.authorized = true;
        if (cb := _.pending_secure_connect) { _.pending_secure_connect = null; cb(); }
    }

    pub fn emitClose(*_, had_err: bool) {
        _.destroyed = true;
        _.had_error = had_err;
        if (cb := _.pending_close) { _.pending_close = null; cb(had_err); }
    }
}

pub fn isTLSSocket(socket: SocketState): bool { return socket.encrypted; }

pub fn deferToConnect(socket: *SocketState, listeners: Listeners) {
    if (socket.writable && !socket.connecting) {
        if (cb := listeners.connect) cb();
        if (isTLSSocket(socket.*) && listeners.secure_connect != null) {
            if (socket.authorized) listeners.secure_connect.?() else if (!socket.has_auth_error) socket.pending_secure_connect = listeners.secure_connect;
        }
        if (listeners.close != null) socket.pending_close = listeners.close;
    } else if (socket.connecting) {
        socket.pending_connect = listeners.connect;
        if (isTLSSocket(socket.*) && !socket.has_auth_error) socket.pending_secure_connect = listeners.secure_connect;
        socket.pending_close = listeners.close;
    } else if (socket.destroyed) {
        if (cb := listeners.close) cb(socket.had_error);
    }
}
