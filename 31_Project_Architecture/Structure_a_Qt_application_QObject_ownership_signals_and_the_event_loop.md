# Structure a Qt application: QObject ownership, signals, and the event loop

**Category:** Project Architecture  
**Standard:** C++17 (Qt 6)  
**Reference:** <https://doc.qt.io/qt-6/object.html>  

---

## Topic Overview

Qt is the most widely used cross-platform C++ application framework: GUI (Widgets and Qt Quick/QML), networking, databases, and an event loop that ties them together. Writing Qt code that stays maintainable depends on three mechanisms that differ from standard C++ habits.

**Ownership by parent.** Every `QObject` can have a parent. When a parent is destroyed, it deletes its children. Widgets placed in a window, timers owned by a controller, and network replies owned by a manager are all freed this way, so idiomatic Qt code uses `new` with a parent and no matching `delete`:

```cpp
auto* window = new QWidget;                            // top level: you own it (or create it on the stack)
auto* button = new QPushButton("Save", window);        // owned by window
auto* layout = new QVBoxLayout(window);                // owned by window
```

**Signals and slots.** Objects communicate through *signals* (declared in the class, emitted with `emit`) connected to *slots* or any callable. Connections are type-checked at compile time with the pointer-to-member syntax, and they disconnect automatically when either object is destroyed:

```cpp
connect(button, &QPushButton::clicked, this, &Editor::save);
connect(slider, &QSlider::valueChanged, this, [this](int v) { setZoom(v); });
```

**The event loop.** `QApplication::exec()` runs the loop that delivers input events, timers, network notifications and queued signals. Code must return to it quickly: a slot that blocks for a second freezes the whole user interface for that second.

Classes declaring signals or slots need the `Q_OBJECT` macro and are processed by Qt's meta-object compiler (moc), which CMake runs automatically with `set(CMAKE_AUTOMOC ON)`.

---

## Self-Assessment

### Q1: Build a small window with parent ownership and connections

<!-- compile: needs third-party library Qt 6 (QtWidgets) -->
```cpp
#include <QApplication>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    QWidget window;                                    // on the stack: destroyed at end of main
    auto* label  = new QLabel("Clicked 0 times", &window);
    auto* button = new QPushButton("Click me", &window);
    auto* layout = new QVBoxLayout(&window);
    layout->addWidget(label);
    layout->addWidget(button);

    int clicks = 0;
    QObject::connect(button, &QPushButton::clicked, label, [&clicks, label] {
        label->setText(QString("Clicked %1 times").arg(++clicks));
    });                                                // context object 'label': the connection
                                                       // is removed if label is destroyed first
    window.setWindowTitle("Counter");
    window.show();
    return app.exec();                                 // event loop runs until the window closes
}
```

The `QLabel`, `QPushButton` and layout are deleted by `window`'s destructor. Mixing this with `std::unique_ptr` for the same objects would delete them twice, so let Qt's parent system own `QObject`s and use standard smart pointers for your own non-`QObject` data.

### Q2: Keep the UI responsive while doing slow work

Anything slower than a few milliseconds belongs off the GUI thread. The simplest correct pattern is `QtConcurrent::run` plus a `QFutureWatcher` whose `finished` signal arrives back on the GUI thread:

<!-- compile: needs third-party library Qt 6 (QtWidgets, QtConcurrent) -->
```cpp
#include <QFutureWatcher>
#include <QLabel>
#include <QtConcurrent>

QString expensive_report(QString path);   // takes seconds; touches no widgets

void start_report(QLabel* status, const QString& path) {
    status->setText("Working...");
    auto* watcher = new QFutureWatcher<QString>(status);          // owned by the label
    QObject::connect(watcher, &QFutureWatcher<QString>::finished, status, [watcher, status] {
        status->setText(watcher->result());                        // back on the GUI thread
        watcher->deleteLater();
    });
    watcher->setFuture(QtConcurrent::run(expensive_report, path)); // runs in Qt's thread pool
}
```

The rule that makes this safe is *thread affinity*. Every `QObject` belongs to the thread it was created in, and widgets may only be touched from the GUI thread. A signal emitted in another thread and connected to an object in the GUI thread is delivered as a *queued* connection: Qt copies the arguments and posts an event, so the slot runs later in the receiver's thread. `deleteLater()` schedules deletion through the same event loop, which is the safe way to delete an object from inside one of its own signals.

### Q3: How should business logic be separated from Qt?

Keep Qt at the edges, as you would any framework:

- **Core logic in plain C++.** Domain types, algorithms and storage formats should not depend on `QObject`, `QString` or the event loop. That keeps them testable without a `QApplication` and reusable in command-line tools or servers.
- **Thin `QObject` adapters.** A view-model or controller class exposes the core to the UI through signals, slots and `Q_PROPERTY` (which QML binds to), converting between `std::string` and `QString` at that boundary.
- **Models for lists and tables.** Expose collections through `QAbstractListModel`/`QAbstractTableModel` subclasses, so views update incrementally instead of being rebuilt.
- **One owner per object.** Either a Qt parent or a C++ owner, never both.

This structure also makes it practical to move between Qt Widgets and Qt Quick, or to replace Qt entirely, without rewriting the application's logic.

---

## Notes

- Qt containers (`QList`, `QString`) use implicit sharing (copy-on-write). Mixing them freely with standard containers is fine, but convert at module boundaries rather than everywhere.
- `QPointer<T>` is a guarded pointer that becomes null when the `QObject` is destroyed, useful when a non-owning reference may outlive its target.
- Never block the GUI thread with `sleep`, synchronous network calls or `QFuture::waitForFinished()`. Use signals, timers, or the work-offloading pattern above.
- Qt is available under the LGPL v3, GPL v3 and commercial licenses. Check which applies before shipping, especially for static linking.
