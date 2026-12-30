#![no_std]
#![no_main]
#![windows_subsystem = "windows"]
use core::{
    fmt::{self, Write},
    mem::{size_of, zeroed},
    ptr::{null, null_mut},
};
use windows_sys::{
    core::w,
    Wdk::Graphics::Direct3D::*,
    Win32::{
        Foundation::*,
        Graphics::Gdi::*,
        NetworkManagement::IpHelper::*,
        Storage::FileSystem::*,
        System::{
            Ioctl::*, LibraryLoader::*, Power::*, SystemInformation::*, Threading::*,
            WindowsProgramming::QueryUnbiasedInterruptTime, IO::*,
        },
        UI::WindowsAndMessaging::*,
    },
};
#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    unsafe { ExitProcess(2) }
}
include!("sensors.rs");
include!("ui.rs");
