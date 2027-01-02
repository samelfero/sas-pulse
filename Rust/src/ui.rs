#[link(name = "user32")]
extern "system" {
    fn GetDpiForWindow(w: HWND) -> u32;
    fn GetDpiForSystem() -> u32;
    fn SetProcessDpiAwarenessContext(context: isize) -> i32;
}
fn px(n: i32, d: u32) -> i32 {
    (n * d as i32 + 48) / 96
}

fn rect(left: i32, top: i32, right: i32, bottom: i32) -> RECT {
    RECT {
        left,
        top,
        right,
        bottom,
    }
}
extern "C" {
    fn thermal_map(i: u32, kind: i32, disk: u32, gpu: LUID);
    fn thermal_run(on: i32);
    fn zone_refresh() -> i32;
    fn chart_side(width: i32, height: i32, rows: i32, zones: i32) -> i32;
    fn draw_reading(
        dc: HDC,
        x: i32,
        y: i32,
        right: i32,
        height: i32,
        text: *const u16,
        len: i32,
        degrees: *const u16,
    );
    fn draw_zones(dc: HDC, top: i32, width: i32, height: i32, side: i32, font: HFONT);
    fn thermal_value(i: u32) -> i32;
}
struct Panel {
    thermal: bool,
    zones: i32,
    temps: [i32; 40],
    side: i32,
    model: Model,
    dc: HDC,
    large: HFONT,
    small: HFONT,
    remaining: u32,
    bmp: HBITMAP,
    width: i32,
    height: i32,
    th: i32,
    sh: i32,
}
unsafe fn label(dc: HDC, x: i32, y: i32, width: i32, h: i32, s: &Text, f: HFONT) {
    SelectObject(dc, f);
    let mut area = rect(x, y, width - 5, y + h);
    DrawTextW(
        dc,
        s.0.as_ptr(),
        s.1 as i32,
        &mut area,
        DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS | DT_VCENTER,
    );
}
impl Panel {
    unsafe fn resize(&mut self, w: HWND) {
        let mut rc = zeroed();
        GetClientRect(w, &mut rc);
        if rc.right == 0 || rc.bottom == 0 {
            return;
        }
        if !self.dc.is_null() {
            DeleteDC(self.dc);
            DeleteObject(self.bmp);
            DeleteObject(self.large);
            DeleteObject(self.small);
        }
        self.width = rc.right;
        self.height = rc.bottom;
        let screen = GetDC(w);
        let dc = CreateCompatibleDC(screen);
        self.dc = dc;
        self.bmp = CreateCompatibleBitmap(screen, rc.right, rc.bottom);
        ReleaseDC(w, screen);
        SelectObject(dc, self.bmp);
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SetBkMode(dc, TRANSPARENT as i32);
        SetTextColor(dc, 0xffffff);
        SetDCBrushColor(dc, 0x191919);
        FillRect(dc, &rc, GetStockObject(DC_BRUSH));
        let font = |s| CreateFontW(s, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 5, 0, w!("Segoe UI"));
        self.zones = zone_refresh();
        self.side = chart_side(rc.right, rc.bottom, self.model.len as i32, self.zones);
        let unit = ((self.side + 2) / 5).max(1);
        self.large = font(-(self.side * 4 + 7) / 15);
        self.small = font(-unit);
        let mut tm: TEXTMETRICW = zeroed();
        SelectObject(dc, self.large);
        GetTextMetricsW(dc, &mut tm);
        self.th = tm.tmHeight;
        SelectObject(dc, self.small);
        GetTextMetricsW(dc, &mut tm);
        self.sh = tm.tmHeight;
        self.draw(w, true);
        InvalidateRect(w, null(), 0);
    }
    unsafe fn draw(&self, w: HWND, first: bool) {
        let dc = self.dc;
        let brush = GetStockObject(DC_BRUSH);
        let width = self.width;
        let gw = self.side;
        let x = 5 + gw + (gw * 2 + 7) / 15;
        for (i, r) in self.model.rows[..self.model.len].iter().enumerate() {
            if !first && !r.dirty {
                continue;
            }
            let y = 5 + (gw + gw / 10) * i as i32;
            let end = y + gw;
            let row = rect(5, y, width - 5, end);
            SetDCBrushColor(dc, if i == 0 { 0x262626 } else { 0x191919 });
            FillRect(dc, &row, brush);
            SetDCBrushColor(dc, 0x767676);
            FrameRect(dc, &rect(5, y, 5 + gw, end), brush);
            let scale = if r.net == 0 {
                100
            } else {
                r.history
                    .iter()
                    .flatten()
                    .copied()
                    .max()
                    .unwrap_or(1)
                    .max(1)
            } as u64;
            let mut a: [POINT; N] = zeroed();
            let mut b = a;
            let mut fill: [POINT; N + 2] = zeroed();
            for (j, p) in r.history.iter().enumerate() {
                let xx = 6 + j as i32 * (gw - 3) / (N as i32 - 1);
                let point = |v: u32| POINT {
                    x: xx,
                    y: end - 2 - ((v as u64 * (end - y - 3) as u64 + scale / 2) / scale) as i32,
                };
                a[j] = point(p[0]);
                b[j] = point(p[1]);
                fill[j] = POINT {
                    x: xx,
                    y: a[j].y.min(b[j].y),
                };
            }
            fill[N] = POINT {
                x: gw + 3,
                y: end - 2,
            };
            fill[N + 1] = POINT { x: 6, y: end - 2 };
            let c = r.color;
            let shade = |n: u32| ((((c >> n) & 255u32) / 5) + 18) << n;
            SetDCBrushColor(dc, shade(0) | shade(8) | shade(16));
            SelectObject(dc, GetStockObject(NULL_PEN));
            Polygon(dc, fill.as_ptr(), fill.len() as i32);
            SelectObject(dc, GetStockObject(DC_PEN));
            SetDCPenColor(dc, c);
            Polyline(dc, a.as_ptr(), N as i32);
            if r.net != 0 {
                SetDCPenColor(dc, 0xcab1ff);
                Polyline(dc, b.as_ptr(), N as i32);
            }
            let sh = self.sh.min((end - y - self.th) / 2).max(1);
            let mut top =
                y + ((end - y - self.th - sh * if r.sub.1 == 0 { 1 } else { 2 }) / 2).max(0);
            label(dc, x, top, width, self.th, &r.title, self.large);
            top += self.th;
            if r.sub.1 != 0 {
                label(dc, x, top, width, sh, &r.sub, self.small);
                top += sh;
            }
            if self.thermal && self.temps[i] > 0 {
                let mut value: Text = zeroed();
                put!(value, "{}°C", self.temps[i]);
                SelectObject(dc, self.small);
                draw_reading(
                    dc,
                    x,
                    top,
                    width - 5,
                    sh,
                    r.value.0.as_ptr(),
                    r.value.1 as i32,
                    value.0.as_ptr(),
                );
            } else {
                label(dc, x, top, width, sh, &r.value, self.small);
            }
            if !first {
                InvalidateRect(w, &row, 0);
            }
        }
        if self.thermal && self.zones > 0 {
            let top = 5 + self.model.len as i32 * (gw + gw / 10);
            draw_zones(dc, top, width, self.height, gw, self.small);
            if !first {
                InvalidateRect(w, &rect(5, top, width - 5, self.height - 5), 0);
            }
        }
    }
}
unsafe fn monitor_area(m: HMONITOR) -> MONITORINFO {
    let mut info: MONITORINFO = zeroed();
    info.cbSize = size_of::<MONITORINFO>() as u32;
    if GetMonitorInfoW(m, &mut info) == 0 {
        SystemParametersInfoW(SPI_GETWORKAREA, 0, (&raw mut info.rcWork).cast(), 0);
    }
    info
}
unsafe extern "system" fn window(w: HWND, m: u32, a: usize, b: isize) -> isize {
    if m == WM_WINDOWPOSCHANGING {
        let pos = b as *mut WINDOWPOS;
        let p = *pos;
        if p.flags & (SWP_NOMOVE | SWP_NOSIZE) == 0 && p.cx > 0 && p.cy > 0 {
            let target = rect(p.x, p.y, p.x + p.cx, p.y + p.cy);
            let area = monitor_area(MonitorFromRect(&target, MONITOR_DEFAULTTONEAREST)).rcWork;
            let width = area.right - area.left;
            let height = area.bottom - area.top;
            let limit = px(250, GetDpiForWindow(w));
            let result = DefWindowProcW(w, m, a, b);
            let p = &mut *pos;
            if p.cx == limit
                && p.x >= area.left + width / 2 - 2
                && p.x + limit < area.right
                && ((p.y - area.top).abs() <= 2 || (p.y + p.cy - area.bottom).abs() <= 2)
                && ((p.cy - height).abs() <= 2 || (2 * p.cy - height).abs() <= 4)
            {
                p.x = area.right - limit;
            }
            return result;
        }
    }
    if m == WM_NCCALCSIZE {
        return 0;
    }
    if m == WM_GETMINMAXINFO {
        let mut d = GetDpiForWindow(w);
        if d == 0 {
            d = GetDpiForSystem()
        }
        let p = &mut *(b as *mut MINMAXINFO);
        let mi = monitor_area(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST));
        let limit = mi.rcWork.bottom - mi.rcWork.top;
        p.ptMinTrackSize = POINT {
            x: px(180, d),
            y: px(300, d).min(limit),
        };
        p.ptMaxTrackSize = POINT {
            x: px(250, d),
            y: limit,
        };
        p.ptMaxSize = p.ptMaxTrackSize;
        p.ptMaxPosition = POINT {
            x: mi.rcWork.left - mi.rcMonitor.left,
            y: mi.rcWork.top - mi.rcMonitor.top,
        };
        return 0;
    }
    if matches!(m, WM_EXITSIZEMOVE | WM_DISPLAYCHANGE | WM_SETTINGCHANGE) && IsIconic(w) == 0 {
        let area = monitor_area(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST)).rcWork;
        let mut r = zeroed();
        GetWindowRect(w, &mut r);
        if r.bottom - r.top > area.bottom - area.top {
            SetWindowPos(
                w,
                null_mut(),
                r.left,
                area.top,
                r.right - r.left,
                area.bottom - area.top,
                SWP_NOZORDER | SWP_NOACTIVATE,
            );
        }
    }
    if m == WM_DPICHANGED {
        let mut r = *(b as *const RECT);
        let area = monitor_area(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST)).rcWork;
        let limit = area.bottom - area.top;
        if r.bottom - r.top >= limit {
            r.top = area.top;
            r.bottom = area.bottom;
        }
        let d = a as u16 as u32;
        SetWindowPos(
            w,
            null_mut(),
            r.left,
            r.top,
            (r.right - r.left).clamp(px(180, d), px(250, d)),
            (r.bottom - r.top).clamp(px(300, d).min(limit), limit),
            SWP_NOZORDER | SWP_NOACTIVATE,
        );
        return 0;
    }
    let ptr = GetWindowLongPtrW(w, GWLP_USERDATA) as *mut Panel;
    if ptr.is_null() {
        return DefWindowProcW(w, m, a, b);
    }
    match m {
        WM_SIZE => {
            if a == SIZE_MINIMIZED as usize {
                KillTimer(w, 1);
                thermal_run(0);
                (*ptr).temps = [0; 40];
                (*ptr).model.last = 0;
            } else {
                (*ptr).resize(w);
                SetTimer(w, 1, 1000, None);
            }
        }
        WM_TIMER => {
            if IsIconic(w) != 0 {
                return 0;
            }
            (*ptr).model.sample();
            if (*ptr).thermal {
                thermal_run(1);
                let panel = &mut *ptr;
                for i in 0..panel.model.len {
                    let t = thermal_value(i as u32);
                    if t != panel.temps[i] {
                        panel.temps[i] = t;
                        panel.model.rows[i].dirty = true;
                    }
                }
            }
            if (*ptr).thermal && zone_refresh() != (*ptr).zones {
                (*ptr).resize(w);
            } else {
                (*ptr).draw(w, false);
            }
            if (*ptr).remaining > 0 {
                let mut info = [0u16; 2048];
                let mut pos = 0;
                for r in &(&(*ptr).model.rows)[..(*ptr).model.len] {
                    for s in [&r.title, &r.sub, &r.value] {
                        if pos + s.1 + 1 >= info.len() {
                            break;
                        }
                        info[pos..pos + s.1].copy_from_slice(&s.0[..s.1]);
                        pos += s.1;
                        info[pos] = 32;
                        pos += 1;
                    }
                }
                SetWindowTextW(w, info.as_ptr());
                (*ptr).remaining -= 1;
                if (*ptr).remaining == 0 {
                    DestroyWindow(w);
                }
            }
        }
        WM_PAINT => {
            let mut ps: PAINTSTRUCT = zeroed();
            let d = BeginPaint(w, &mut ps);
            let r = ps.rcPaint;
            BitBlt(
                d,
                r.left,
                r.top,
                r.right - r.left,
                r.bottom - r.top,
                (*ptr).dc,
                r.left,
                r.top,
                SRCCOPY,
            );
            EndPaint(w, &ps);
        }
        WM_NCHITTEST => {
            if IsZoomed(w) != 0 {
                return HTCAPTION as isize;
            }
            let mut r = zeroed();
            GetWindowRect(w, &mut r);
            let x = b as i16 as i32;
            let y = (b >> 16) as i16 as i32;
            let l = x < r.left + 6;
            let h = x >= r.right - 6;
            return (if y < r.top + 6 {
                if l {
                    HTTOPLEFT
                } else if h {
                    HTTOPRIGHT
                } else {
                    HTTOP
                }
            } else if y >= r.bottom - 6 {
                if l {
                    HTBOTTOMLEFT
                } else if h {
                    HTBOTTOMRIGHT
                } else {
                    HTBOTTOM
                }
            } else if l {
                HTLEFT
            } else if h {
                HTRIGHT
            } else {
                HTCAPTION
            }) as isize;
        }
        WM_NCLBUTTONDBLCLK if a == HTCAPTION as usize => {
            ShowWindow(
                w,
                if IsZoomed(w) != 0 {
                    SW_RESTORE
                } else {
                    SW_MAXIMIZE
                },
            );
        }
        WM_NCRBUTTONUP | WM_CONTEXTMENU => {
            let root = LoadMenuW(GetModuleHandleW(null()), 102usize as *const u16);
            if root.is_null() {
                return 0;
            }
            let menu = GetSubMenu(root, 0);
            CheckMenuItem(
                menu,
                201,
                MF_BYCOMMAND
                    | if (*ptr).thermal {
                        MF_CHECKED
                    } else {
                        MF_UNCHECKED
                    },
            );
            let sub = GetSubMenu(menu, 0);
            let zoom = IsZoomed(w) != 0;
            for i in 0..4 {
                EnableMenuItem(
                    sub,
                    i,
                    MF_BYPOSITION
                        | if (i == 0) == zoom {
                            MF_ENABLED
                        } else {
                            MF_GRAYED
                        },
                );
            }
            let mut pt = POINT {
                x: b as i16 as i32,
                y: (b >> 16) as i16 as i32,
            };
            if m == WM_CONTEXTMENU && b == -1 {
                pt = POINT { x: 12, y: 12 };
                ClientToScreen(w, &mut pt);
            }
            let cmd = TrackPopupMenu(
                menu,
                TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
                pt.x,
                pt.y,
                0,
                w,
                null(),
            );
            DestroyMenu(root);
            if cmd != 0 {
                PostMessageW(
                    w,
                    if cmd == 201 {
                        WM_COMMAND
                    } else {
                        WM_SYSCOMMAND
                    },
                    cmd as usize,
                    0,
                );
            }
        }
        WM_COMMAND if a == 201 => {
            (*ptr).thermal = !(*ptr).thermal;
            (*ptr).temps = [0; 40];
            thermal_run(((*ptr).thermal && IsIconic(w) == 0) as i32);
            (*ptr).resize(w);
            InvalidateRect(w, null(), 0);
        }
        WM_KEYDOWN if a == 27 => {
            DestroyWindow(w);
        }
        WM_DESTROY => {
            thermal_run(0);
            PostQuitMessage(0)
        }
        _ => return DefWindowProcW(w, m, a, b),
    }
    0
}
#[link(name = "kernel32")]
extern "system" {
    fn GetCommandLineW() -> *const u16;
}
#[no_mangle]
pub unsafe extern "system" fn start() -> ! {
    SetProcessDpiAwarenessContext(-4);
    let dpi = GetDpiForSystem();
    let mut p: Panel = zeroed();
    p.model.detect();
    for (i, r) in p.model.rows[..p.model.len].iter().enumerate() {
        thermal_map(
            i as u32,
            if !r.disk.is_null() {
                1
            } else if r.gpu.LowPart != 0 || r.gpu.HighPart != 0 {
                2
            } else {
                0
            },
            r.id,
            r.gpu,
        );
    }
    p.model.sample();
    let cmd = GetCommandLineW();
    let mut n = 0;
    while *cmd.add(n) != 0 {
        n += 1
    }
    if core::slice::from_raw_parts(cmd, n).ends_with(&[32, 47, 116, 101, 115, 116, 101]) {
        p.remaining = 12
    }

    let mut wc: WNDCLASSW = zeroed();
    wc.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = Some(window);
    wc.hInstance = GetModuleHandleW(null());
    wc.lpszClassName = w!("Sa's Pulse");
    wc.hIcon = LoadIconW(wc.hInstance, 101usize as *const u16);
    wc.hCursor = LoadCursorW(null_mut(), IDC_ARROW);
    RegisterClassW(&wc);
    let mut area: RECT = zeroed();
    SystemParametersInfoW(SPI_GETWORKAREA, 0, (&raw mut area).cast(), 0);
    let w = CreateWindowExW(
        WS_EX_APPWINDOW,
        wc.lpszClassName,
        wc.lpszClassName,
        WS_OVERLAPPEDWINDOW,
        area.right - px(220, dpi),
        area.top + px(20, dpi),
        px(200, dpi),
        px(350, dpi),
        null_mut(),
        null_mut(),
        wc.hInstance,
        null(),
    );
    if w.is_null() {
        ExitProcess(1)
    }
    #[link(name = "dwmapi")]
    extern "system" {
        fn DwmSetWindowAttribute(w: HWND, id: u32, data: *const u32, size: u32) -> i32;
    }
    DwmSetWindowAttribute(w, 34, &0xfffffffe, 4);
    p.resize(w);
    SetWindowLongPtrW(w, GWLP_USERDATA, (&raw mut p) as isize);
    ShowWindow(w, SW_SHOWNORMAL);
    SetTimer(w, 1, 1000, None);
    let mut msg = zeroed();
    while GetMessageW(&mut msg, null_mut(), 0, 0) > 0 {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    DeleteDC(p.dc);
    DeleteObject(p.bmp);
    DeleteObject(p.large);
    DeleteObject(p.small);
    for r in &p.model.rows[..p.model.len] {
        if !r.disk.is_null() {
            CloseHandle(r.disk);
        }
    }
    ExitProcess(0)
}
