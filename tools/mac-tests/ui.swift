// Uses the app like a person: finds what is on the screen by its text (as a
// screen reader does) and clicks it with the mouse.
//
//   ui <pid> windows              how many windows are open, and their titles
//   ui <pid> find <text> [s]      waits up to s seconds until the text is there
//   ui <pid> click <text> [s]     ... and clicks it
//   ui <pid> key <code> [cmd,shift,alt]
//   ui <pid> type <text>          into the field that has the cursor
//   ui <pid> front                brings the app to the front
//   ui <pid> dump                 every text on the screen
import AppKit
import ApplicationServices

func fail(_ text: String) -> Never {
  FileHandle.standardError.write((text + "\n").data(using: .utf8)!)
  exit(1)
}
let a = CommandLine.arguments
guard a.count >= 3, let pid = pid_t(a[1]) else { fail("ui <pid> <command>") }
let app = AXUIElementCreateApplication(pid)
AXUIElementSetMessagingTimeout(app, 5)

func get(_ e: AXUIElement, _ name: String) -> CFTypeRef? {
  var v: CFTypeRef?
  return AXUIElementCopyAttributeValue(e, name as CFString, &v) == .success ? v : nil
}
func list(_ e: AXUIElement, _ name: String) -> [AXUIElement] { get(e, name) as? [AXUIElement] ?? [] }
func texts(_ e: AXUIElement) -> [String] {
  [kAXTitleAttribute, kAXValueAttribute, kAXDescriptionAttribute].compactMap { get(e, $0) as? String }
    .filter { !$0.isEmpty }
}
func windows() -> [AXUIElement] { list(app, kAXWindowsAttribute) }
func frame(_ e: AXUIElement) -> CGRect? {
  guard let p = get(e, kAXPositionAttribute), let s = get(e, kAXSizeAttribute) else { return nil }
  var point = CGPoint.zero, size = CGSize.zero
  AXValueGetValue(p as! AXValue, .cgPoint, &point)
  AXValueGetValue(s as! AXValue, .cgSize, &size)
  return CGRect(origin: point, size: size)
}
func search(_ e: AXUIElement, _ text: String, _ depth: Int = 0) -> AXUIElement? {
  if texts(e).contains(text), let f = frame(e), f.width > 1, f.height > 1 { return e }
  if depth > 40 { return nil }
  for c in list(e, kAXChildrenAttribute) {
    if let hit = search(c, text, depth + 1) { return hit }
  }
  return nil
}
func wait(_ text: String, _ seconds: Double) -> AXUIElement {
  let end = Date().addingTimeInterval(seconds)
  repeat {
    for w in windows() { if let e = search(w, text) { return e } }
    usleep(300_000)
  } while Date() < end
  fail("not on the screen: \(text)")
}
func dump(_ e: AXUIElement, _ depth: Int) {
  let t = texts(e)
  if !t.isEmpty {
    print(String(repeating: " ", count: depth) + "\(get(e, kAXRoleAttribute) as? String ?? "?") \(t)")
  }
  var v: CFTypeRef?
  let error = AXUIElementCopyAttributeValue(e, kAXChildrenAttribute as CFString, &v)
  if error != .success && error != .noValue && error != .attributeUnsupported {
    print("\(get(e, kAXRoleAttribute) as? String ?? "?"): asking for what is inside failed (\(error.rawValue))")
  }
  if depth < 40 { list(e, kAXChildrenAttribute).forEach { dump($0, depth + 1) } }
}

let seconds = a.count > 4 ? Double(a[4]) ?? 10 : 10
switch a[2] {
case "trusted":
  print(AXIsProcessTrusted(), "screen", NSScreen.main?.frame ?? .zero, NSScreen.main?.visibleFrame ?? .zero)
case "windows":
  let w = windows()
  print(w.count, w.map { "\((get($0, kAXTitleAttribute) as? String) ?? "") \(frame($0) ?? .zero)" })
case "find":
  _ = wait(a[3], seconds)
case "click":
  guard let f = frame(wait(a[3], seconds)) else { fail("no place on the screen: \(a[3])") }
  let p = CGPoint(x: f.midX, y: f.midY)
  var hit: AXUIElement?
  AXUIElementCopyElementAtPosition(AXUIElementCreateSystemWide(), Float(p.x), Float(p.y), &hit)
  print("click \(a[3]) at \(Int(p.x)),\(Int(p.y)); there is \(hit.map(texts) ?? [])")
  let source = CGEventSource(stateID: .hidSystemState)
  // a hand does not jump: come from nearby, rest, press, let go
  for (type, dx, pause) in [(CGEventType.mouseMoved, -6.0, 60), (.mouseMoved, 0, 150),
                            (.leftMouseDown, 0, 90), (.leftMouseUp, 0, 400)] {
    let e = CGEvent(mouseEventSource: source, mouseType: type,
                    mouseCursorPosition: CGPoint(x: p.x + dx, y: p.y), mouseButton: .left)
    if type != .mouseMoved { e?.setIntegerValueField(.mouseEventClickState, value: 1) }
    e?.post(tap: .cghidEventTap)
    usleep(useconds_t(pause * 1000))
  }
case "key":
  guard let code = CGKeyCode(a[3]) else { fail("which key?") }
  var flags: CGEventFlags = []
  for m in (a.count > 4 ? a[4] : "").split(separator: ",") {
    if m == "cmd" { flags.insert(.maskCommand) }
    if m == "shift" { flags.insert(.maskShift) }
    if m == "alt" { flags.insert(.maskAlternate) }
  }
  for down in [true, false] {
    let e = CGEvent(keyboardEventSource: nil, virtualKey: code, keyDown: down)
    e?.flags = flags
    e?.post(tap: .cghidEventTap)
    usleep(50_000)
  }
case "type":
  for letter in a[3] {
    let utf16 = Array(String(letter).utf16)
    for down in [true, false] {
      let e = CGEvent(keyboardEventSource: nil, virtualKey: 0, keyDown: down)
      e?.keyboardSetUnicodeString(stringLength: utf16.count, unicodeString: utf16)
      e?.post(tap: .cghidEventTap)
      usleep(30_000)
    }
  }
case "front":
  NSRunningApplication(processIdentifier: pid)?.activate(options: [.activateAllWindows])
case "dump":
  windows().forEach { dump($0, 0) }
default:
  fail("unknown command: \(a[2])")
}
