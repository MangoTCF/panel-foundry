//! Windows x64 native GUI bindings for TesmioLoader mods.
//!
//! Obtain the service from `TsmPluginStart`. Registered callbacks and their user
//! pointers must outlive the process. Game handles passed to a callback are
//! borrowed for that invocation. Do not unwind a Rust panic across the C ABI.

#![no_std]

use core::ffi::{CStr, c_char, c_int, c_uint, c_void};
use core::mem::{offset_of, size_of};
use core::ptr::NonNull;

pub const SERVICE: &CStr = c"wrsr.gui";
pub const VERSION: c_uint = 1;
pub const MENU_SERVICE: &CStr = c"wrsr.gui.menu";
pub const MENU_VERSION: c_uint = 1;
pub const TESMIO_API_VERSION: c_uint = 4;
/// Canonical Windows wide code unit, independent of the build host.
pub type Wide = u16;
pub type Object = *mut c_void;

#[repr(i32)]
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum ToolbarAnchor {
    BeforeResidenceRelocate = 1,
    BuildingToolbarEnd = 2,
}

#[repr(i32)]
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Visibility {
    Hidden = 0,
    Disabled = 1,
    Enabled = 2,
}

#[repr(C)]
pub struct BuildingWindow {
    pub game: Object,
    pub window: Object,
    pub building: Object,
}

pub type ButtonState = unsafe extern "C" fn(Object, *const BuildingWindow) -> Visibility;
pub type ButtonTooltip = unsafe extern "C" fn(Object, *const BuildingWindow) -> *const Wide;
pub type ButtonActivate = unsafe extern "C" fn(Object, *const BuildingWindow);

#[repr(C)]
pub struct Button {
    pub id: *const c_char,
    pub icon_path: *const c_char,
    pub priority: c_int,
    pub user: Object,
    pub state: Option<ButtonState>,
    pub tooltip: Option<ButtonTooltip>,
    pub activate: Option<ButtonActivate>,
}

pub type MenuLabel = unsafe extern "C" fn(Object, Object) -> *const Wide;
pub type MenuActivate = unsafe extern "C" fn(Object, Object);
pub type MenuCount = unsafe extern "C" fn(Object, Object) -> c_uint;
pub type MenuItemLabel = unsafe extern "C" fn(Object, Object, c_uint) -> *const Wide;
pub type MenuItemActivate = unsafe extern "C" fn(Object, Object, c_uint);

#[repr(C)]
pub struct MenuEntry {
    pub id: *const c_char,
    pub priority: c_int,
    pub user: Object,
    pub label: Option<MenuLabel>,
    pub activate: Option<MenuActivate>,
}

#[repr(C)]
pub struct MenuPage {
    pub id: *const c_char,
    pub user: Object,
    pub title: Option<MenuLabel>,
    pub item_count: Option<MenuCount>,
    pub item_label: Option<MenuItemLabel>,
    pub activate: Option<MenuItemActivate>,
}

#[repr(C)]
pub struct MenuFrame {
    pub width: f32,
    pub height: f32,
    pub pointer_x: f32,
    pub pointer_y: f32,
    pub clicked: c_int,
    pub escape_pressed: c_int,
    pub fill: Option<unsafe extern "C" fn(f32, f32, f32, f32, c_uint)>,
    pub text: Option<unsafe extern "C" fn(f32, f32, c_uint, *const Wide)>,
}

pub type MenuDraw = unsafe extern "C" fn(Object, *const MenuFrame);

#[repr(C)]
pub struct MenuApi {
    pub size: usize,
    pub add_after_workshop: Option<unsafe extern "C" fn(*const MenuEntry) -> c_int>,
    pub add_canvas:
        Option<unsafe extern "C" fn(*const c_char, MenuDraw, Object) -> c_int>,
}

impl MenuApi {
    /// Connect to the optional menu service during TsmPluginStart.
    ///
    /// # Safety
    ///
    /// The host and the returned service must remain valid for 'a. Strings
    /// and callback data registered through the service outlive the process.
    pub unsafe fn connect<'a>(host: *const TsmHost) -> Option<&'a Self> {
        let host = NonNull::new(host.cast_mut())?.as_ptr();
        if (unsafe { (*host).struct_size } as usize)
            < offset_of!(TsmHost, consume) + size_of::<Option<Consume>>()
        {
            return None;
        }
        let consume = unsafe { (*host).consume }?;
        let raw = unsafe { consume(MENU_SERVICE.as_ptr(), MENU_VERSION) };
        if raw.is_null() || (unsafe { raw.cast::<usize>().read() }) < size_of::<Self>() {
            return None;
        }
        Some(unsafe { &*raw.cast::<Self>() })
    }
}

#[repr(u32)]
#[derive(Clone, Copy)]
pub enum MenuStock {
    Paper = 0,
    Column,
    Previous,
    Next,
    Decrease,
    Increase,
}

#[repr(C)]
#[derive(Default)]
pub struct MenuColumn {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
    pub heading_y: f32,
    pub content_y: f32,
}

#[repr(C)]
pub struct MenuStyleApi {
    pub size: usize,
    pub draw: Option<unsafe extern "C" fn(MenuStock, f32, f32, f32, f32, c_uint) -> c_int>,
    pub heading: Option<unsafe extern "C" fn(f32, f32, *const Wide) -> c_int>,
    pub main_menu_column: Option<unsafe extern "C" fn(*mut MenuColumn) -> c_int>,
}

impl MenuStyleApi {
    /// Connect during TsmPluginStart. Use the methods from a menu canvas callback.
    ///
    /// # Safety
    ///
    /// The host and returned service must remain valid for 'a.
    pub unsafe fn connect<'a>(host: *const TsmHost) -> Option<&'a Self> {
        unsafe { connect_optional(host, c"wrsr.gui.menu.style") }
    }
}

type EditTool = unsafe extern "C" fn(*const c_char, *const c_char, *const c_char) -> c_int;

#[repr(C)]
pub struct ConstructionApi {
    pub size: usize,
    pub move_tool: Option<EditTool>,
    pub add_stock_tool: Option<EditTool>,
}

#[repr(C)]
pub struct LocaleApi {
    pub size: usize,
    pub is_russian: Option<unsafe extern "C" fn() -> c_int>,
}

unsafe fn connect_optional<'a, Api>(host: *const TsmHost, service: &CStr) -> Option<&'a Api> {
    let host = NonNull::new(host.cast_mut())?.as_ptr();
    if (unsafe { (*host).struct_size } as usize)
        < offset_of!(TsmHost, consume) + size_of::<Option<Consume>>()
    {
        return None;
    }
    let consume = unsafe { (*host).consume }?;
    let raw = unsafe { consume(service.as_ptr(), 1) };
    if raw.is_null() || (unsafe { raw.cast::<usize>().read() }) < size_of::<Api>() {
        return None;
    }
    Some(unsafe { &*raw.cast::<Api>() })
}

impl ConstructionApi {
    /// Connect during TsmPluginStart.
    ///
    /// # Safety
    ///
    /// The host and returned service must remain valid for 'a.
    pub unsafe fn connect<'a>(host: *const TsmHost) -> Option<&'a Self> {
        unsafe { connect_optional(host, c"wrsr.gui.construction") }
    }

    /// Queue a native palette reorder during TsmPluginStart.
    pub fn move_tool(&self, category: &CStr, tool: &CStr, before: Option<&CStr>) -> bool {
        self.move_tool.is_some_and(|edit| unsafe {
            edit(category.as_ptr(), tool.as_ptr(), before.map_or(core::ptr::null(), CStr::as_ptr)) != 0
        })
    }

    /// Queue an additional stock tool entry during TsmPluginStart.
    pub fn add_stock_tool(&self, category: &CStr, tool: &CStr, before: Option<&CStr>) -> bool {
        self.add_stock_tool.is_some_and(|edit| unsafe {
            edit(category.as_ptr(), tool.as_ptr(), before.map_or(core::ptr::null(), CStr::as_ptr)) != 0
        })
    }
}

impl LocaleApi {
    /// Connect during TsmPluginStart.
    ///
    /// # Safety
    ///
    /// The host and returned service must remain valid for 'a.
    pub unsafe fn connect<'a>(host: *const TsmHost) -> Option<&'a Self> {
        unsafe { connect_optional(host, c"wrsr.gui.locale") }
    }

    /// # Safety
    ///
    /// Call on the game's GUI thread.
    pub unsafe fn is_russian(&self) -> bool {
        self.is_russian.is_some_and(|check| unsafe { check() != 0 })
    }
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Rect {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub width: f32,
    pub height: f32,
}

#[repr(C)]
pub struct Quad {
    pub panel: Object,
    pub u0: f32,
    pub v0: f32,
    pub u1: f32,
    pub v1: f32,
    pub rotation: f32,
    pub clip: c_int,
}

#[repr(C)]
pub struct HitTest {
    pub panel: Object,
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub x_margin: f32,
    pub y_margin: f32,
}

#[repr(C)]
pub struct Call {
    pub integer: [u64; 4],
    pub vector: [[u64; 2]; 4],
    pub stack_arguments: *mut u64,
    pub result: u64,
    pub vector_result: [u64; 2],
    /// Native address, replace only with a function of the same ABI.
    pub target: Object,
}

pub type DrawHook = unsafe extern "C" fn(Object, c_uint, *mut Quad) -> c_int;
pub type HitHook = unsafe extern "C" fn(Object, c_uint, *mut HitTest) -> c_int;
pub type LabelHook = unsafe extern "C" fn(Object, c_uint, c_int, *const Wide) -> *const Wide;
pub type CallHook = unsafe extern "C" fn(Object, c_uint, *mut Call) -> c_int;

pub type StockPopupBody = unsafe extern "C" fn(Object);

#[repr(C)]
pub struct PopupBody {
    pub popup: Object,
    pub stock_body: Option<StockPopupBody>,
    pub body_rva: c_uint,
}

pub type PopupBodyHook = unsafe extern "C" fn(Object, *const PopupBody) -> c_int;

/// The original v1 service prefix. Compatible optional fields follow it.
#[repr(C)]
pub struct RawApi {
    pub size: usize,
    pub add_button: Option<unsafe extern "C" fn(ToolbarAnchor, *const Button) -> c_int>,
    pub hook_draw: Option<unsafe extern "C" fn(c_uint, DrawHook, Object) -> c_int>,
    pub hook_hit_test: Option<unsafe extern "C" fn(c_uint, HitHook, Object) -> c_int>,
    pub hook_label: Option<unsafe extern "C" fn(c_uint, LabelHook, Object) -> c_int>,
    pub draw: Option<unsafe extern "C" fn(*const Quad)>,
    pub hit_test: Option<unsafe extern "C" fn(*const HitTest) -> c_int>,
    pub get_rectangle: Option<unsafe extern "C" fn(Object, *mut Rect)>,
    pub set_rectangle: Option<unsafe extern "C" fn(Object, *const Rect)>,
    pub hook_call:
        Option<unsafe extern "C" fn(c_uint, *const u8, usize, CallHook, Object) -> c_int>,
    pub add_main_menu_entry: Option<unsafe extern "C" fn(*const MenuEntry) -> c_int>,
    pub add_main_menu_page: Option<unsafe extern "C" fn(*const MenuPage) -> c_int>,
    pub open_main_menu_page: Option<unsafe extern "C" fn(*const c_char) -> c_int>,
    pub close_main_menu_page: Option<unsafe extern "C" fn()>,
}

/// Layout through the optional shared-popup method.
#[repr(C)]
pub struct RawApiWithPopupBody {
    pub base: RawApi,
    pub hook_popup_body: Option<unsafe extern "C" fn(c_uint, PopupBodyHook, Object) -> c_int>,
}

pub type Consume = unsafe extern "C" fn(*const c_char, c_uint) -> *const c_void;
pub type PluginLog = unsafe extern "C" fn(*const c_char, ...);

/// Minimal TesmioLoader host prefix, with unused ABI slots omitted by name.
#[repr(C)]
pub struct TsmHost {
    pub api_version: c_uint,
    pub struct_size: c_uint,
    reserved_before_log: [usize; 6],
    pub log: Option<PluginLog>,
    reserved_before_consume: [usize; 9],
    pub consume: Option<Consume>,
}

/// TesmioLoader plugin metadata, written during `TsmPluginInit`.
#[repr(C)]
pub struct PluginInfo {
    pub name: *const c_char,
    pub version: *const c_char,
}

/// Borrowed pointer to the versioned service. Use only on the game thread.
pub struct Gui {
    table: NonNull<RawApi>,
}

impl Gui {
    /// Connect after TesmioLoader's initial registration phase.
    ///
    /// # Safety
    ///
    /// `host` must point to the TesmioLoader table for this process. The service
    /// remains valid for the lifetime of the plugin.
    pub unsafe fn connect(host: *const TsmHost) -> Option<Self> {
        let host = NonNull::new(host.cast_mut())?.as_ptr();
        let size = unsafe { (*host).struct_size } as usize;
        if size < offset_of!(TsmHost, consume) + size_of::<Option<Consume>>() {
            return None;
        }
        let consume = unsafe { (*host).consume }?;
        unsafe { Self::from_raw(consume(SERVICE.as_ptr(), VERSION).cast()) }
    }

    /// Create a view of a table obtained with the service name and version.
    ///
    /// # Safety
    ///
    /// The pointer must either be null or point to an aligned, live GUI service
    /// table whose first field reports the size of its valid memory.
    pub unsafe fn from_raw(raw: *const RawApi) -> Option<Self> {
        let table = NonNull::new(raw.cast_mut())?;
        let size = unsafe { raw.cast::<usize>().read() };
        (size >= size_of::<RawApi>()).then_some(Self { table })
    }

    /// Direct access to the original ABI prefix. Callback lifetime requirements apply.
    pub fn raw(&self) -> &RawApi {
        unsafe { self.table.as_ref() }
    }

    /// Copy a toolbar descriptor into the native registration list.
    ///
    /// # Safety
    ///
    /// The descriptor's pointers and functions must remain valid for the
    /// process lifetime. Call only during the plugin start phase.
    pub unsafe fn add_button(&self, anchor: ToolbarAnchor, button: &Button) -> bool {
        self.raw()
            .add_button
            .is_some_and(|add| unsafe { add(anchor, button) != 0 })
    }

    /// Register a main menu entry.
    ///
    /// # Safety
    ///
    /// The descriptor's pointers and functions must remain valid for the
    /// process lifetime. Call only during the plugin start phase.
    pub unsafe fn add_entry(&self, entry: &MenuEntry) -> bool {
        self.raw()
            .add_main_menu_entry
            .is_some_and(|add| unsafe { add(entry) != 0 })
    }

    /// Register a main menu page.
    ///
    /// # Safety
    ///
    /// The descriptor's pointers and functions must remain valid for the
    /// process lifetime. Call only during the plugin start phase.
    pub unsafe fn add_page(&self, page: &MenuPage) -> bool {
        self.raw()
            .add_main_menu_page
            .is_some_and(|add| unsafe { add(page) != 0 })
    }

    /// Open a registered page from a native main menu activation callback.
    pub fn open_page(&self, id: &CStr) -> bool {
        self.raw()
            .open_main_menu_page
            .is_some_and(|open| unsafe { open(id.as_ptr()) != 0 })
    }

    /// Close the native main menu page and return to the stock menu.
    pub fn close_page(&self) {
        if let Some(close) = self.raw().close_main_menu_page {
            unsafe { close() };
        }
    }

    /// Register a shared popup body callback. A zero RVA matches the whole family.
    /// Returns false if the provider lacks the optional method or rejects the hook.
    ///
    /// # Safety
    ///
    /// `hook` and `user` must remain valid for the process lifetime. Register
    /// during plugin start. Treat the popup and stock body as borrowed for the
    /// callback. Return zero after manually invoking the stock body.
    pub unsafe fn on_popup_body(
        &self,
        body_rva: c_uint,
        hook: PopupBodyHook,
        user: Object,
    ) -> bool {
        if self.raw().size < size_of::<RawApiWithPopupBody>() {
            return false;
        }
        let table = self.table.cast::<RawApiWithPopupBody>();
        unsafe {
            table
                .as_ref()
                .hook_popup_body
                .is_some_and(|install| install(body_rva, hook, user) != 0)
        }
    }
}
