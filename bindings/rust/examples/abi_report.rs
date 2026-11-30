use core::mem::{offset_of, size_of};
use core::ptr;
use wrsr_gui::*;

fn verify_optional_popup_method() {
    unsafe extern "C" fn install(rva: u32, callback: PopupBodyHook, user: Object) -> i32 {
        let body = PopupBody {
            popup: ptr::null_mut(),
            stock_body: None,
            body_rva: rva,
        };
        unsafe { callback(user, &body) }
    }

    unsafe extern "C" fn observe(user: Object, body: *const PopupBody) -> i32 {
        unsafe { *user.cast::<u32>() = (*body).body_rva };
        1
    }

    // Function slots are Option<extern fn> and null is a valid slot value.
    let mut legacy: RawApi = unsafe { core::mem::zeroed() };
    legacy.size = size_of::<RawApi>();
    let client = unsafe { Gui::from_raw(&legacy) }.unwrap();
    assert!(!unsafe { client.on_popup_body(0, observe, ptr::null_mut()) });

    let mut upgraded = RawApiWithPopupBody {
        base: legacy,
        hook_popup_body: Some(install),
    };
    upgraded.base.size = size_of::<RawApiWithPopupBody>();
    let client = unsafe { Gui::from_raw(&upgraded.base) }.unwrap();
    let mut delivered = 0;
    assert!(unsafe { client.on_popup_body(0x123, observe, ptr::addr_of_mut!(delivered).cast()) });
    assert_eq!(delivered, 0x123);
}

fn main() {
    verify_optional_popup_method();
    println!("WrsrGuiBuildingWindow {}", size_of::<BuildingWindow>());
    println!(
        "WrsrGuiBuildingWindow.game {}",
        offset_of!(BuildingWindow, game)
    );
    println!(
        "WrsrGuiBuildingWindow.window {}",
        offset_of!(BuildingWindow, window)
    );
    println!(
        "WrsrGuiBuildingWindow.building {}",
        offset_of!(BuildingWindow, building)
    );
    println!("WrsrGuiButton {}", size_of::<Button>());
    println!("WrsrGuiButton.id {}", offset_of!(Button, id));
    println!("WrsrGuiButton.iconPath {}", offset_of!(Button, icon_path));
    println!("WrsrGuiButton.priority {}", offset_of!(Button, priority));
    println!("WrsrGuiButton.user {}", offset_of!(Button, user));
    println!("WrsrGuiButton.state {}", offset_of!(Button, state));
    println!("WrsrGuiButton.tooltip {}", offset_of!(Button, tooltip));
    println!("WrsrGuiButton.activate {}", offset_of!(Button, activate));
    println!("WrsrGuiMenuEntry {}", size_of::<MenuEntry>());
    println!("WrsrGuiMenuEntry.id {}", offset_of!(MenuEntry, id));
    println!(
        "WrsrGuiMenuEntry.priority {}",
        offset_of!(MenuEntry, priority)
    );
    println!("WrsrGuiMenuEntry.user {}", offset_of!(MenuEntry, user));
    println!("WrsrGuiMenuEntry.label {}", offset_of!(MenuEntry, label));
    println!(
        "WrsrGuiMenuEntry.activate {}",
        offset_of!(MenuEntry, activate)
    );
    println!("WrsrGuiMenuPage {}", size_of::<MenuPage>());
    println!("WrsrGuiMenuPage.id {}", offset_of!(MenuPage, id));
    println!("WrsrGuiMenuPage.user {}", offset_of!(MenuPage, user));
    println!("WrsrGuiMenuPage.title {}", offset_of!(MenuPage, title));
    println!(
        "WrsrGuiMenuPage.itemCount {}",
        offset_of!(MenuPage, item_count)
    );
    println!(
        "WrsrGuiMenuPage.itemLabel {}",
        offset_of!(MenuPage, item_label)
    );
    println!(
        "WrsrGuiMenuPage.activate {}",
        offset_of!(MenuPage, activate)
    );
    println!("WrsrGuiMenuFrame {}", size_of::<MenuFrame>());
    println!("WrsrGuiMenuFrame.width {}", offset_of!(MenuFrame, width));
    println!("WrsrGuiMenuFrame.height {}", offset_of!(MenuFrame, height));
    println!("WrsrGuiMenuFrame.pointerX {}", offset_of!(MenuFrame, pointer_x));
    println!("WrsrGuiMenuFrame.pointerY {}", offset_of!(MenuFrame, pointer_y));
    println!("WrsrGuiMenuFrame.clicked {}", offset_of!(MenuFrame, clicked));
    println!("WrsrGuiMenuFrame.escapePressed {}", offset_of!(MenuFrame, escape_pressed));
    println!("WrsrGuiMenuFrame.fill {}", offset_of!(MenuFrame, fill));
    println!("WrsrGuiMenuFrame.text {}", offset_of!(MenuFrame, text));
    println!("WrsrGuiMenuApi {}", size_of::<MenuApi>());
    println!("WrsrGuiMenuApi.size {}", offset_of!(MenuApi, size));
    println!("WrsrGuiMenuApi.addAfterWorkshop {}", offset_of!(MenuApi, add_after_workshop));
    println!("WrsrGuiMenuApi.addCanvas {}", offset_of!(MenuApi, add_canvas));
    println!("WrsrGuiMenuColumn {}", size_of::<MenuColumn>());
    println!("WrsrGuiMenuColumn.x {}", offset_of!(MenuColumn, x));
    println!("WrsrGuiMenuColumn.y {}", offset_of!(MenuColumn, y));
    println!("WrsrGuiMenuColumn.width {}", offset_of!(MenuColumn, width));
    println!("WrsrGuiMenuColumn.height {}", offset_of!(MenuColumn, height));
    println!("WrsrGuiMenuColumn.headingY {}", offset_of!(MenuColumn, heading_y));
    println!("WrsrGuiMenuColumn.contentY {}", offset_of!(MenuColumn, content_y));
    println!("WrsrGuiMenuStyleApi {}", size_of::<MenuStyleApi>());
    println!("WrsrGuiMenuStyleApi.size {}", offset_of!(MenuStyleApi, size));
    println!("WrsrGuiMenuStyleApi.draw {}", offset_of!(MenuStyleApi, draw));
    println!("WrsrGuiMenuStyleApi.heading {}", offset_of!(MenuStyleApi, heading));
    println!("WrsrGuiMenuStyleApi.mainMenuColumn {}", offset_of!(MenuStyleApi, main_menu_column));
    println!("WrsrGuiRect {}", size_of::<Rect>());
    println!("WrsrGuiRect.x {}", offset_of!(Rect, x));
    println!("WrsrGuiRect.y {}", offset_of!(Rect, y));
    println!("WrsrGuiRect.z {}", offset_of!(Rect, z));
    println!("WrsrGuiRect.width {}", offset_of!(Rect, width));
    println!("WrsrGuiRect.height {}", offset_of!(Rect, height));
    println!("WrsrGuiQuad {}", size_of::<Quad>());
    println!("WrsrGuiQuad.panel {}", offset_of!(Quad, panel));
    println!("WrsrGuiQuad.u0 {}", offset_of!(Quad, u0));
    println!("WrsrGuiQuad.v0 {}", offset_of!(Quad, v0));
    println!("WrsrGuiQuad.u1 {}", offset_of!(Quad, u1));
    println!("WrsrGuiQuad.v1 {}", offset_of!(Quad, v1));
    println!("WrsrGuiQuad.rotation {}", offset_of!(Quad, rotation));
    println!("WrsrGuiQuad.clip {}", offset_of!(Quad, clip));
    println!("WrsrGuiHitTest {}", size_of::<HitTest>());
    println!("WrsrGuiHitTest.panel {}", offset_of!(HitTest, panel));
    println!("WrsrGuiHitTest.x {}", offset_of!(HitTest, x));
    println!("WrsrGuiHitTest.y {}", offset_of!(HitTest, y));
    println!("WrsrGuiHitTest.z {}", offset_of!(HitTest, z));
    println!("WrsrGuiHitTest.xMargin {}", offset_of!(HitTest, x_margin));
    println!("WrsrGuiHitTest.yMargin {}", offset_of!(HitTest, y_margin));
    println!("WrsrGuiCall {}", size_of::<Call>());
    println!("WrsrGuiCall.integer {}", offset_of!(Call, integer));
    println!("WrsrGuiCall.vector {}", offset_of!(Call, vector));
    println!(
        "WrsrGuiCall.stackArguments {}",
        offset_of!(Call, stack_arguments)
    );
    println!("WrsrGuiCall.result {}", offset_of!(Call, result));
    println!(
        "WrsrGuiCall.vectorResult {}",
        offset_of!(Call, vector_result)
    );
    println!("WrsrGuiCall.target {}", offset_of!(Call, target));
    println!("WrsrGuiPopupBody {}", size_of::<PopupBody>());
    println!("WrsrGuiPopupBody.popup {}", offset_of!(PopupBody, popup));
    println!(
        "WrsrGuiPopupBody.stockBody {}",
        offset_of!(PopupBody, stock_body)
    );
    println!(
        "WrsrGuiPopupBody.bodyRva {}",
        offset_of!(PopupBody, body_rva)
    );

    println!("WrsrGuiApi {}", size_of::<RawApiWithPopupBody>());
    println!("WrsrGuiApi.size {}", offset_of!(RawApi, size));
    println!("WrsrGuiApi.addButton {}", offset_of!(RawApi, add_button));
    println!("WrsrGuiApi.hookDraw {}", offset_of!(RawApi, hook_draw));
    println!(
        "WrsrGuiApi.hookHitTest {}",
        offset_of!(RawApi, hook_hit_test)
    );
    println!("WrsrGuiApi.hookLabel {}", offset_of!(RawApi, hook_label));
    println!("WrsrGuiApi.draw {}", offset_of!(RawApi, draw));
    println!("WrsrGuiApi.hitTest {}", offset_of!(RawApi, hit_test));
    println!(
        "WrsrGuiApi.getRectangle {}",
        offset_of!(RawApi, get_rectangle)
    );
    println!(
        "WrsrGuiApi.setRectangle {}",
        offset_of!(RawApi, set_rectangle)
    );
    println!("WrsrGuiApi.hookCall {}", offset_of!(RawApi, hook_call));
    println!(
        "WrsrGuiApi.addMainMenuEntry {}",
        offset_of!(RawApi, add_main_menu_entry)
    );
    println!(
        "WrsrGuiApi.addMainMenuPage {}",
        offset_of!(RawApi, add_main_menu_page)
    );
    println!(
        "WrsrGuiApi.openMainMenuPage {}",
        offset_of!(RawApi, open_main_menu_page)
    );
    println!(
        "WrsrGuiApi.closeMainMenuPage {}",
        offset_of!(RawApi, close_main_menu_page)
    );
    println!(
        "WrsrGuiApi.hookPopupBody {}",
        offset_of!(RawApiWithPopupBody, hook_popup_body)
    );

    println!("TsmHost.structSize {}", offset_of!(TsmHost, struct_size));
    println!("TsmHost.log {}", offset_of!(TsmHost, log));
    println!("TsmHost.consume {}", offset_of!(TsmHost, consume));
    println!("TsmPluginInfo {}", size_of::<PluginInfo>());
    println!("TsmPluginInfo.name {}", offset_of!(PluginInfo, name));
    println!("TsmPluginInfo.version {}", offset_of!(PluginInfo, version));
    println!("TSM_API_VERSION {}", TESMIO_API_VERSION);
}
