// Resident incremental checker daemon (`cpc daemon` / `cpc check --incremental`) (#2).

use crate::incremental::{IncrementalCheckResult, QueryDb};
use serde::{Deserialize, Serialize};
use std::fs;
use std::io::{self, BufRead, BufReader, Write};
use std::os::unix::fs::MetadataExt;
use std::os::unix::net::{UnixListener, UnixStream};
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::time::{Duration, Instant};

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(tag = "op", rename_all = "snake_case")]
pub enum DaemonRequest {
    Check {
        path: PathBuf,
        #[serde(default)]
        strict: bool,
        #[serde(default)]
        strict_raii: bool,
        #[serde(default)]
        brief: bool,
        #[serde(default)]
        json: bool,
        #[serde(default)]
        max: Option<usize>,
    },
    Status,
    Stop,
    Invalidate {
        path: PathBuf,
    },
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(tag = "kind", rename_all = "snake_case")]
pub enum DaemonResponse {
    CheckResult {
        result: IncrementalCheckResult,
    },
    Status {
        pid: u32,
        revision: u64,
        cached_files: usize,
        uptime_secs: u64,
        total_requests: u64,
        cache_hits: u64,
    },
    Ok {
        message: String,
    },
    Error {
        message: String,
    },
}

pub fn default_socket_path() -> PathBuf {
    let uid = fs::metadata("/proc/self")
        .map(|m| m.uid())
        .or_else(|_| {
            std::env::var("UID")
                .ok()
                .and_then(|s| s.parse::<u32>().ok())
                .ok_or_else(|| io::Error::new(io::ErrorKind::NotFound, "uid"))
        })
        .unwrap_or(0);
    PathBuf::from(format!("/tmp/cpc-daemon-{}.sock", uid))
}

/// Run the resident incremental checker daemon on `socket_path` until `Stop` or `idle_timeout_secs`.
pub fn run_daemon(socket_path: &Path, idle_timeout_secs: u64) -> anyhow::Result<()> {
    if socket_path.exists() {
        // If another daemon is already listening on this socket, exit cleanly.
        if UnixStream::connect(socket_path).is_ok() {
            return Ok(());
        }
        let _ = fs::remove_file(socket_path);
    }

    if let Some(parent) = socket_path.parent() {
        if !parent.as_os_str().is_empty() {
            let _ = fs::create_dir_all(parent);
        }
    }

    let listener = UnixListener::bind(socket_path).map_err(|e| {
        anyhow::anyhow!(
            "failed to bind daemon socket '{}': {}",
            socket_path.display(),
            e
        )
    })?;
    listener.set_nonblocking(true)?;

    let mut db = QueryDb::new();
    let started_at = Instant::now();
    let mut last_activity = Instant::now();
    let mut total_requests: u64 = 0;
    let mut cache_hits: u64 = 0;

    loop {
        match listener.accept() {
            Ok((stream, _)) => {
                last_activity = Instant::now();
                let should_stop = handle_connection(
                    stream,
                    &mut db,
                    started_at,
                    &mut total_requests,
                    &mut cache_hits,
                );
                if should_stop {
                    break;
                }
            }
            Err(ref e) if e.kind() == io::ErrorKind::WouldBlock => {
                if idle_timeout_secs > 0 && last_activity.elapsed().as_secs() >= idle_timeout_secs {
                    break;
                }
                std::thread::sleep(Duration::from_millis(1));
            }
            Err(_) => break,
        }
    }

    let _ = fs::remove_file(socket_path);
    Ok(())
}

fn handle_connection(
    mut stream: UnixStream,
    db: &mut QueryDb,
    started_at: Instant,
    total_requests: &mut u64,
    cache_hits: &mut u64,
) -> bool {
    let _ = stream.set_nonblocking(false);
    let _ = stream.set_read_timeout(Some(Duration::from_secs(30)));
    let _ = stream.set_write_timeout(Some(Duration::from_secs(30)));

    let mut line = String::new();
    let read_res = {
        let mut reader = BufReader::new(&stream);
        reader.read_line(&mut line)
    };

    if read_res.is_err() || line.trim().is_empty() {
        return false;
    }

    let req: DaemonRequest = match serde_json::from_str(line.trim()) {
        Ok(r) => r,
        Err(e) => {
            let resp = DaemonResponse::Error {
                message: format!("invalid request: {}", e),
            };
            let _ = write_response(&mut stream, &resp);
            return false;
        }
    };

    *total_requests += 1;
    let mut should_stop = false;

    let resp = match req {
        DaemonRequest::Check {
            path,
            strict,
            strict_raii,
            ..
        } => {
            let result = db.check_file_incremental(&path, strict, strict_raii);
            if result.cache_hit {
                *cache_hits += 1;
            }
            DaemonResponse::CheckResult { result }
        }
        DaemonRequest::Status => DaemonResponse::Status {
            pid: std::process::id(),
            revision: db.revision,
            cached_files: db.files.len(),
            uptime_secs: started_at.elapsed().as_secs(),
            total_requests: *total_requests,
            cache_hits: *cache_hits,
        },
        DaemonRequest::Stop => {
            should_stop = true;
            DaemonResponse::Ok {
                message: "daemon stopping".to_string(),
            }
        }
        DaemonRequest::Invalidate { path } => {
            db.invalidate(&path);
            DaemonResponse::Ok {
                message: format!("invalidated {}", path.display()),
            }
        }
    };

    let _ = write_response(&mut stream, &resp);
    should_stop
}

fn write_response(stream: &mut UnixStream, resp: &DaemonResponse) -> io::Result<()> {
    let mut s = serde_json::to_string(resp).unwrap_or_else(|_| {
        "{\"kind\":\"error\",\"message\":\"serialization failed\"}".to_string()
    });
    s.push('\n');
    stream.write_all(s.as_bytes())?;
    stream.flush()
}

pub fn client_send(socket_path: &Path, req: &DaemonRequest) -> anyhow::Result<DaemonResponse> {
    let mut stream = UnixStream::connect(socket_path)?;
    let _ = stream.set_read_timeout(Some(Duration::from_secs(30)));
    let _ = stream.set_write_timeout(Some(Duration::from_secs(30)));

    let mut payload = serde_json::to_string(req)?;
    payload.push('\n');
    stream.write_all(payload.as_bytes())?;
    stream.flush()?;

    let mut line = String::new();
    let mut reader = BufReader::new(&stream);
    reader.read_line(&mut line)?;
    let resp: DaemonResponse = serde_json::from_str(line.trim())?;
    Ok(resp)
}

pub fn client_status(socket_path: &Path) -> anyhow::Result<DaemonResponse> {
    client_send(socket_path, &DaemonRequest::Status)
}

pub fn client_stop(socket_path: &Path) -> anyhow::Result<DaemonResponse> {
    client_send(socket_path, &DaemonRequest::Stop)
}

fn spawn_daemon_background(socket_path: &Path) -> io::Result<()> {
    let exe = std::env::current_exe()?;
    Command::new(exe)
        .arg("daemon")
        .arg("--socket")
        .arg(socket_path)
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .spawn()?;
    Ok(())
}

/// Send a `Check` request to the resident daemon.
///
/// If the daemon is not running and `auto_spawn` is true, spawns `cpc daemon --socket <path>`
/// in the background and polls up to 200ms for readiness. If the daemon is still unreachable,
/// seamlessly falls back to a local `QueryDb` check so incremental checking never fails.
pub fn client_check(
    socket_path: &Path,
    req: DaemonRequest,
    auto_spawn: bool,
) -> anyhow::Result<IncrementalCheckResult> {
    // 1. Fast path: daemon already running
    if let Ok(DaemonResponse::CheckResult { result }) = client_send(socket_path, &req) {
        return Ok(result);
    }

    // 2. Auto-spawn background daemon and wait up to 200ms
    if auto_spawn && spawn_daemon_background(socket_path).is_ok() {
        let deadline = Instant::now() + Duration::from_millis(200);
        while Instant::now() < deadline {
            std::thread::sleep(Duration::from_millis(10));
            if let Ok(DaemonResponse::CheckResult { result }) = client_send(socket_path, &req) {
                return Ok(result);
            }
        }
    }

    // 3. Seamless local fallback using persisted QueryDb
    let (path, strict, strict_raii) = match req {
        DaemonRequest::Check {
            path,
            strict,
            strict_raii,
            ..
        } => (path, strict, strict_raii),
        _ => {
            return Err(anyhow::anyhow!(
                "client_check requires DaemonRequest::Check"
            ))
        }
    };
    let cache_path = QueryDb::default_cache_path(&path);
    let mut db = QueryDb::load(&cache_path);
    let result = db.check_file_incremental(&path, strict, strict_raii);
    let _ = db.save(&cache_path);
    Ok(result)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_daemon_check_hit_status_and_stop() {
        let pid = std::process::id();
        let sock = PathBuf::from(format!("/tmp/cpc-daemon-test-{}.sock", pid));
        let _ = fs::remove_file(&sock);

        let cp_file = std::env::temp_dir().join(format!("cpc_daemon_test_{}.cp", pid));
        fs::write(&cp_file, "pub fn answer(): i32 {\n    return 42;\n}\n").unwrap();

        let sock_srv = sock.clone();
        let handle = std::thread::spawn(move || {
            run_daemon(&sock_srv, 30).unwrap();
        });

        // Wait until daemon socket is ready
        let deadline = Instant::now() + Duration::from_secs(2);
        while !sock.exists() && Instant::now() < deadline {
            std::thread::sleep(Duration::from_millis(5));
        }

        let req = DaemonRequest::Check {
            path: cp_file.clone(),
            strict: false,
            strict_raii: false,
            brief: false,
            json: false,
            max: None,
        };

        // 1. First check -> miss
        let r1 = client_check(&sock, req.clone(), false).unwrap();
        assert!(!r1.cache_hit);
        assert_eq!(r1.error_count, 0);

        // 2. Second check -> hit
        let r2 = client_check(&sock, req, false).unwrap();
        assert!(r2.cache_hit);
        assert_eq!(r2.error_count, 0);

        // 3. Status check
        match client_status(&sock).unwrap() {
            DaemonResponse::Status {
                cached_files,
                cache_hits,
                ..
            } => {
                assert!(cached_files >= 1);
                assert!(cache_hits >= 1);
            }
            other => panic!("unexpected status response: {:?}", other),
        }

        // 4. Stop daemon
        match client_stop(&sock).unwrap() {
            DaemonResponse::Ok { .. } => {}
            other => panic!("unexpected stop response: {:?}", other),
        }

        handle.join().unwrap();
        let _ = fs::remove_file(&cp_file);
        let _ = fs::remove_file(&sock);
    }
}
