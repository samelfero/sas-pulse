#[derive(Clone, Copy, PartialEq)]
struct Text([u16; 128], usize);
impl Text {
    fn set(&mut self, s: &[u16]) {
        self.1 = s.iter().take(127).take_while(|&&x| x != 0).count();
        self.0[..self.1].copy_from_slice(&s[..self.1]);
        self.0[self.1] = 0;
    }
}
impl Write for Text {
    fn write_str(&mut self, s: &str) -> fmt::Result {
        for c in s.encode_utf16() {
            if self.1 == 127 {
                break;
            }
            self.0[self.1] = c;
            self.1 += 1;
        }
        self.0[self.1] = 0;
        Ok(())
    }
}
macro_rules! put {($s:expr,$($t:tt)*)=>{{ let dest=&mut $s; dest.1=0;let _=write!(dest,$($t)*); }}}
const N: usize = 58;
struct Row {
    title: Text,
    sub: Text,
    value: Text,
    color: u32,
    ticks: u64,
    idle: u64,
    disk: HANDLE,
    id: u32,
    net: u64,
    gpu: LUID,
    nodes: usize,
    busy: [u64; 64],
    history: [[u32; 2]; N],
    dirty: bool,
}
struct Model {
    rows: [Row; 40],
    len: usize,
    last: u64,
}
unsafe fn ioctl<T>(h: HANDLE, code: u32, q: Option<&STORAGE_PROPERTY_QUERY>, out: &mut T) -> bool {
    let mut n = 0;
    let (p, len) = match q {
        Some(v) => (
            v as *const _ as _,
            size_of::<STORAGE_PROPERTY_QUERY>() as u32,
        ),
        None => (null(), 0),
    };
    DeviceIoControl(
        h,
        code,
        p,
        len,
        out as *mut _ as _,
        size_of::<T>() as u32,
        &mut n,
        null_mut(),
    ) != 0
}
impl Model {
    fn add(&mut self, c: u32) -> &mut Row {
        self.len += 1;
        let r = &mut self.rows[self.len - 1];
        r.color = c;
        r
    }
    unsafe fn detect(&mut self) {
        put!(self.add(0xeec52c).title, "CPU");
        put!(self.add(0xff9958).title, "Memória");
        let mask = GetLogicalDrives();
        for i in 0..26 {
            if mask & (1 << i) == 0 {
                continue;
            }
            let letter = (b'A' + i) as char;
            let mut path: Text = zeroed();
            put!(path, "{}:\\", letter);
            if !matches!(GetDriveTypeW(path.0.as_ptr()), 2 | 3) {
                continue;
            }
            put!(path, r"\\.\{}:", letter);
            let h = CreateFileW(path.0.as_ptr(), 0, 3, null(), OPEN_EXISTING, 0, null_mut());
            if h == INVALID_HANDLE_VALUE {
                continue;
            }
            let mut id: STORAGE_DEVICE_NUMBER = zeroed();
            if !ioctl(h, IOCTL_STORAGE_GET_DEVICE_NUMBER, None, &mut id) {
                CloseHandle(h);
                continue;
            }
            if let Some(r) = self.rows[2..self.len]
                .iter_mut()
                .find(|r| r.id == id.DeviceNumber)
            {
                r.title.1 -= 1;
                let _ = write!(r.title, " {}:)", letter);
                CloseHandle(h);
                continue;
            }
            let r = self.add(0x2fcc98);
            r.id = id.DeviceNumber;
            r.disk = h;
            put!(r.title, "Disco {} ({}:)", r.id, letter);
            let mut q: STORAGE_PROPERTY_QUERY = zeroed();
            let mut desc = [0u64; 128];
            ioctl(h, IOCTL_STORAGE_QUERY_PROPERTY, Some(&q), &mut desc);
            let bus = (*desc.as_ptr().cast::<STORAGE_DEVICE_DESCRIPTOR>()).BusType;
            q.PropertyId = StorageDeviceSeekPenaltyProperty;
            let mut seek: DEVICE_SEEK_PENALTY_DESCRIPTOR = zeroed();
            let ok = ioctl(h, IOCTL_STORAGE_QUERY_PROPERTY, Some(&q), &mut seek);
            let kind = if bus == BusTypeUsb {
                "USB"
            } else if bus == BusTypeNvme {
                "SSD (NVMe)"
            } else if !ok {
                "Disco"
            } else if seek.IncursSeekPenalty {
                "HDD"
            } else {
                "SSD"
            };
            put!(
                r.sub,
                "{}{}",
                kind,
                if bus == BusTypeSata { " (SATA)" } else { "" }
            );
        }
        let mut table = null_mut();
        if GetIfTable2(&mut table) == 0 {
            for i in 0..(*table).NumEntries as usize {
                let e = &*core::ptr::addr_of!((*table).Table)
                    .cast::<MIB_IF_ROW2>()
                    .add(i);
                if self.len >= 34
                    || e.OperStatus != 1
                    || e.InterfaceAndOperStatusFlags._bitfield & 1 == 0
                {
                    continue;
                }
                let r = self.add(0x9469f5);
                r.net = e.InterfaceLuid.Value;
                put!(
                    r.title,
                    "{}",
                    if e.Type == 71 { "Wi-Fi" } else { "Ethernet" }
                );
                r.sub.set(&e.Alias);
            }
            FreeMibTable(table.cast());
        }
        let mut index = 0;
        for i in 0..64 {
            let mut d: DISPLAY_DEVICEW = zeroed();
            d.cb = size_of::<DISPLAY_DEVICEW>() as u32;
            if EnumDisplayDevicesW(null(), i, &mut d, 0) == 0 || self.len == 40 {
                break;
            }
            let mut a: D3DKMT_OPENADAPTERFROMGDIDISPLAYNAME = zeroed();
            a.DeviceName = d.DeviceName;
            if D3DKMTOpenAdapterFromGdiDisplayName(&mut a) < 0 {
                continue;
            }
            D3DKMTCloseAdapter(&D3DKMT_CLOSEADAPTER {
                hAdapter: a.hAdapter,
            });
            let l = a.AdapterLuid;
            if self.rows[..self.len]
                .iter()
                .any(|r| r.gpu.LowPart == l.LowPart && r.gpu.HighPart == l.HighPart)
            {
                continue;
            }
            let mut q: D3DKMT_QUERYSTATISTICS = zeroed();
            q.Type = D3DKMT_QUERYSTATISTICS_ADAPTER;
            q.AdapterLuid = l;
            let r = self.add(0xe76dd3);
            r.gpu = l;
            r.sub.set(&d.DeviceString);
            put!(r.title, "GPU {}", index);
            index += 1;
            if D3DKMTQueryStatistics(&raw mut q) >= 0 {
                r.nodes = (q.QueryResult.AdapterInformation.NodeCount as usize).min(64)
            }
        }
    }
    unsafe fn sample(&mut self) {
        let mut now = 0;
        QueryUnbiasedInterruptTime(&mut now);
        let dt = if self.last == 0 {
            0
        } else {
            now.saturating_sub(self.last)
        };
        self.last = now;
        for (i, r) in self.rows[..self.len].iter_mut().enumerate() {
            let old = r.value;
            put!(r.value, "—");
            let mut v = [0; 2];
            if i == 0 {
                let (mut x, mut y, mut z) = zeroed();
                if GetSystemTimes(&mut x, &mut y, &mut z) != 0 {
                    let t =
                        |s: FILETIME| ((s.dwHighDateTime as u64) << 32) | s.dwLowDateTime as u64;
                    v[0] = r.activity(t(y) + t(z), t(x), dt);
                }
                let mut p = [[0u32; 6]; 256];
                if CallNtPowerInformation(
                    ProcessorInformation,
                    null(),
                    0,
                    p.as_mut_ptr().cast(),
                    6144,
                ) == 0
                {
                    let mhz = p[0][2];
                    if mhz > 0 {
                        let _ = write!(r.value, " {},{:02} GHz", mhz / 1000, mhz % 1000 / 10);
                    }
                }
            } else if i == 1 {
                let mut m: MEMORYSTATUSEX = zeroed();
                m.dwLength = size_of::<MEMORYSTATUSEX>() as u32;
                if GlobalMemoryStatusEx(&mut m) != 0 && m.ullTotalPhys > 0 {
                    let used = m.ullTotalPhys - m.ullAvailPhys;
                    let gb = |x: u64| (x * 10 + (1 << 29)) >> 30;
                    let (a, b) = (gb(used), gb(m.ullTotalPhys));
                    v[0] = ((used * 100 + m.ullTotalPhys / 2) / m.ullTotalPhys) as u32;
                    put!(
                        r.value,
                        "{},{}/{},{} GB ({}%)",
                        a / 10,
                        a % 10,
                        b / 10,
                        b % 10,
                        v[0]
                    );
                }
            } else if !r.disk.is_null() {
                let mut d: DISK_PERFORMANCE = zeroed();
                if ioctl(r.disk, IOCTL_DISK_PERFORMANCE, None, &mut d) {
                    v[0] = r.activity(d.QueryTime as u64, d.IdleTime as u64, dt);
                }
            } else if r.net != 0 {
                let mut e: MIB_IF_ROW2 = zeroed();
                e.InterfaceLuid.Value = r.net;
                if GetIfEntry2(&mut e) == 0 {
                    if dt > 0 && e.OutOctets >= r.ticks && e.InOctets >= r.idle {
                        let rate =
                            |x: u64| ((x.saturating_mul(80000) / dt).min(u32::MAX as u64)) as u32;
                        v = [rate(e.OutOctets - r.ticks), rate(e.InOctets - r.idle)];
                        let (k, u) = if v[0].max(v[1]) < 10000 {
                            (1, "Kbps")
                        } else {
                            (1000, "Mbps")
                        };
                        let (a, b) = (v[0] / k, v[1] / k);
                        put!(
                            r.value,
                            "S: {},{} R: {},{} {}",
                            a / 10,
                            a % 10,
                            b / 10,
                            b % 10,
                            u
                        );
                    }
                    r.ticks = e.OutOctets;
                    r.idle = e.InOctets;
                }
            } else {
                let mut q: D3DKMT_QUERYSTATISTICS = zeroed();
                q.Type = D3DKMT_QUERYSTATISTICS_NODE;
                q.AdapterLuid = r.gpu;
                for j in 0..r.nodes {
                    q.Anonymous.QueryNode.NodeId = j as u32;
                    if D3DKMTQueryStatistics(&raw mut q) < 0 {
                        r.busy[j] = u64::MAX;
                        continue;
                    }
                    let t = q.QueryResult.NodeInformation.GlobalInformation.RunningTime as u64;
                    if dt > 0 && t >= r.busy[j] {
                        v[0] = v[0].max((((t - r.busy[j]) * 100 + dt / 2) / dt).min(100) as u32);
                        put!(r.value, "{}%", v[0]);
                    }
                    r.busy[j] = t;
                }
            }
            r.dirty = old != r.value || r.history.iter().any(|&x| x != v);
            r.history.copy_within(1.., 0);
            r.history[N - 1] = v;
        }
    }
}
impl Row {
    fn activity(&mut self, t: u64, idle: u64, dt: u64) -> u32 {
        let mut n = 0;
        if dt > 0 && self.ticks > 0 && t > self.ticks && idle >= self.idle {
            let span = t - self.ticks;
            n = ((span.saturating_sub(idle - self.idle) * 100 + span / 2) / span) as u32;
            put!(self.value, "{}%", n);
        }
        self.ticks = t;
        self.idle = idle;
        n
    }
}

