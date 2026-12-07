// Type definitions for CP

export class Listeners {
    connect: (&() => void)?,
    secure_connect: (&() => void)?,
    close: (&(bool) => void)?,
}

export class SocketState {
    writable: bool,
    connecting: bool,
    destroyed: bool,
    had_error: bool,
    encrypted: bool,
    authorized: bool,
    has_auth_error: bool,
    pending_connect: (&() => void)?,
    pending_secure_connect: (&() => void)?,
    pending_close: (&(bool) => void)?,
    fn emitConnect(_: auto);
    fn emitSecureConnect(_: auto);
    fn emitClose(_: auto, had_err: bool);
}

export fn isTLSSocket(socket: SocketState): bool;
export fn deferToConnect(socket: &mut SocketState, listeners: Listeners);
