#![no_std]

use core::panic::PanicInfo;
use core::ptr;
use core::sync::atomic::{AtomicPtr, Ordering};
use wrsr_gui::{Gui, MenuEntry, Object, PluginInfo, TESMIO_API_VERSION, TsmHost, Wide};

static HOST: AtomicPtr<TsmHost> = AtomicPtr::new(ptr::null_mut());
static LABEL: [Wide; 18] = wide_ascii(b"Rust binding test\0");

const fn wide_ascii<const N: usize>(bytes: &[u8; N]) -> [Wide; N] {
    let mut wide = [0; N];
    let mut index = 0;
    while index < N {
        wide[index] = bytes[index] as Wide;
        index += 1;
    }
    wide
}

unsafe extern "C" fn label(_: Object, _: Object) -> *const Wide {
    LABEL.as_ptr()
}

unsafe extern "C" fn activate(_: Object, _: Object) {
    let host = HOST.load(Ordering::Relaxed);
    if let Some(log) = unsafe { (*host).log } {
        unsafe { log(c"gui Rust example  native menu entry activated".as_ptr()) };
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn TsmPluginApiVersion() -> u32 {
    TESMIO_API_VERSION
}

/// # Safety
///
/// TesmioLoader supplies both pointers and keeps `host` alive.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn TsmPluginInit(host: *const TsmHost, info: *mut PluginInfo) -> i32 {
    HOST.store(host.cast_mut(), Ordering::Relaxed);
    unsafe {
        (*info).name = c"WRSR GUI Rust example".as_ptr();
        (*info).version = c"1.0".as_ptr();
    }
    0
}

#[unsafe(no_mangle)]
pub extern "C" fn TsmPluginStart() -> i32 {
    let host = HOST.load(Ordering::Relaxed);
    let Some(gui) = (unsafe { Gui::connect(host) }) else {
        return 1;
    };
    let entry = MenuEntry {
        id: c"example.rust.menu".as_ptr(),
        priority: 102,
        user: ptr::null_mut(),
        label: Some(label),
        activate: Some(activate),
    };
    if unsafe { gui.add_entry(&entry) } {
        0
    } else {
        1
    }
}

// Standalone example without a Windows CRT dependency.
#[panic_handler]
fn panic(_: &PanicInfo) -> ! {
    unsafe { core::arch::asm!("ud2", options(noreturn, nomem, nostack)) }
}
