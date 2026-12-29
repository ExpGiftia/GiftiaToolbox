import AppKit

@main struct MenuCheck {
    @MainActor static func main() {
        let app = NSApplication.shared
        let menu = NSMenu()
        for label in ["GiftiaToolbox", "文件", "编辑", "显示", "窗口", "帮助"] {
            let item = NSMenuItem(title: label, action: nil, keyEquivalent: "")
            item.submenu = NSMenu(title: label)
            menu.addItem(item)
        }
        app.mainMenu = menu
        let current = UserDefaults.standard.string(forKey: "interfaceLanguage")
        defer { UserDefaults.standard.set(current, forKey: "interfaceLanguage") }
        let menus = MenuLanguage()
        for (code, labels) in [
            ("en", ["File","Edit","View","Window","Help"]),
            ("ja", ["ファイル","編集","表示","ウインドウ","ヘルプ"]),
            ("zh-Hant", ["檔案","編輯","顯示方式","視窗","輔助說明"]),
            ("zh-Hans", ["文件","编辑","显示","窗口","帮助"])
        ] {
            UserDefaults.standard.set(code, forKey: "interfaceLanguage")
            menus.refresh()
            precondition(menu.items.dropFirst().map(\.title) == labels)
            print("PASS", code, labels)
        }
    }
}
