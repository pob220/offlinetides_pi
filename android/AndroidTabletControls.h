#pragma once

#ifdef __OCPN__ANDROID__

#include <wx/wx.h>
#include <wx/weakref.h>
#include <wx/spinctrl.h>
#include <wx/notebook.h>
#include <wx/scrolwin.h>
#include <wx/listbox.h>
#include <wx/listctrl.h>
#include <QWidget>
#include <QScroller>
#include <QScrollEvent>
#include <QScrollPrepareEvent>
#include <QComboBox>
#include <QStyledItemDelegate>
#include <QApplication>
#include <QScreen>
#include <QTimer>
#include <QKeyEvent>
#include <QLabel>
#include <QSlider>
#include <QTouchEvent>
#include <QMouseEvent>
#include <QAbstractButton>
#include <QElapsedTimer>
#include <QPointer>
#include <QStyle>
#include <wx/slider.h>
#include <QFontMetrics>
#include <QFileInfo>
#include <QAbstractItemView>
#include <QTabWidget>
#include <QTabBar>
#include "ocpn_plugin.h"
#include <functional>
#include <vector>

class OT_AndroidChoiceDelegate : public QStyledItemDelegate {
public:
  explicit OT_AndroidChoiceDelegate(QObject* parent)
      : QStyledItemDelegate(parent) {}
  QSize sizeHint(const QStyleOptionViewItem& option,
                 const QModelIndex& index) const override {
    QSize size = QStyledItemDelegate::sizeHint(option, index);
    size.setHeight(qMax(size.height(), 72));
    return size;
  }
};

inline void OT_WrapAndroidText(wxStaticText* text, const wxString& value,
                               int width) {
  width = qMax(width, 160);
  if (text->GetLabel() != value) text->SetLabel(value);
  if (auto* label = qobject_cast<QLabel*>(text->GetHandle())) {
    label->ensurePolished();
    label->setWordWrap(true);
    const QRect bounds = QFontMetrics(label->font()).boundingRect(
        QRect(0, 0, width, 10000), Qt::TextWordWrap, label->text());
    text->SetMinSize(wxSize(0, bounds.height() + 8));
    text->SetMaxSize(wxSize(width, -1));
  }
}

// wxQt uses wxScrollHelper rather than QScrollArea's content model. Supply
// QScroller's geometry and apply its pixel positions through the wx API.
class OT_AndroidScrollFilter : public QObject {
public:
  OT_AndroidScrollFilter(wxScrolledWindow* window, QWidget* target, QObject* owner)
      : QObject(owner ? owner : target), m_window(window), m_target(target) {
    target->installEventFilter(this);
  }
  ~OT_AndroidScrollFilter() override {
    if (m_target) m_target->removeEventFilter(this);
  }
protected:
  bool eventFilter(QObject*, QEvent* event) override {
    if (!m_window) return false;
    int xUnit, yUnit, x, y;
    m_window->GetScrollPixelsPerUnit(&xUnit, &yUnit);
    m_window->GetViewStart(&x, &y);
    if (event->type() == QEvent::ScrollPrepare) {
      auto* prepare = static_cast<QScrollPrepareEvent*>(event);
      const wxSize view = m_window->GetClientSize();
      const wxSize content = m_window->GetVirtualSize();
      prepare->setViewportSize(QSizeF(view.x, view.y));
      prepare->setContentPosRange(QRectF(0, 0,
          xUnit ? qMax(0, content.x - view.x) : 0,
          yUnit ? qMax(0, content.y - view.y) : 0));
      prepare->setContentPos(QPointF(x * xUnit, y * yUnit));
      prepare->accept();
      return true;
    }
    if (event->type() == QEvent::Scroll) {
      const QPointF position = static_cast<QScrollEvent*>(event)->contentPos();
      m_window->Scroll(xUnit ? qRound(position.x() / xUnit) : -1,
                       yUnit ? qRound(position.y() / yUnit) : -1);
      // wxQt can scroll the viewport pixels without moving reparented static
      // boxes. Lay out their controls at the actual wx scroll offset as well.
      m_window->Layout();
      event->accept();
      return true;
    }
    return false;
  }
private:
  wxWeakRef<wxScrolledWindow> m_window;
  QPointer<QWidget> m_target;
};

inline void OT_EnableAndroidScrolling(wxScrolledWindow* window, QObject* owner = nullptr) {
  QWidget* target = window->GetHandle();
  if (target->property("wrTouchScroll").toBool()) return;
  target->setProperty("wrTouchScroll", true);
  target->setAttribute(Qt::WA_AcceptTouchEvents);
  new OT_AndroidScrollFilter(window, target, owner);
  QScroller::grabGesture(target, QScroller::TouchGesture);
  wxWeakRef<wxScrolledWindow> weakWindow(window);
  const auto afterScroll = [weakWindow](wxScrollWinEvent& event) {
    if (weakWindow) weakWindow->CallAfter([weakWindow]() {
      if (weakWindow) weakWindow->Layout();
    });
    event.Skip();
  };
  for (const auto& type : {wxEVT_SCROLLWIN_TOP, wxEVT_SCROLLWIN_BOTTOM,
                          wxEVT_SCROLLWIN_LINEUP, wxEVT_SCROLLWIN_LINEDOWN,
                          wxEVT_SCROLLWIN_PAGEUP, wxEVT_SCROLLWIN_PAGEDOWN,
                          wxEVT_SCROLLWIN_THUMBTRACK, wxEVT_SCROLLWIN_THUMBRELEASE})
    window->Bind(type, afterScroll);
}

// A swipe beginning over a wxQt button otherwise releases as a click. Forward
// that gesture to the nearest scrolling sheet and click only a stationary tap.
class OT_AndroidButtonDragFilter : public QObject {
public:
  explicit OT_AndroidButtonDragFilter(QWidget* widget, QObject* owner)
      : QObject(owner ? owner : widget), m_widget(widget),
        m_button(qobject_cast<QAbstractButton*>(widget)),
        m_combo(qobject_cast<QComboBox*>(widget)) {
    widget->setAttribute(Qt::WA_AcceptTouchEvents);
    widget->installEventFilter(this);
  }
  ~OT_AndroidButtonDragFilter() override {
    if (m_widget) m_widget->removeEventFilter(this);
  }
protected:
  bool eventFilter(QObject*, QEvent* event) override {
    const bool touch = event->type() == QEvent::TouchBegin ||
        event->type() == QEvent::TouchUpdate || event->type() == QEvent::TouchEnd ||
        event->type() == QEvent::TouchCancel;
    const bool mouse = event->type() == QEvent::MouseButtonPress ||
        event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonRelease;
    if (!touch && !mouse) return false;
    QPoint global;
    bool begin, end, cancel = false;
    if (touch) {
      auto* input = static_cast<QTouchEvent*>(event);
      if (input->touchPoints().isEmpty()) return false;
      global = input->touchPoints().first().screenPos().toPoint();
      begin = event->type() == QEvent::TouchBegin;
      end = event->type() == QEvent::TouchEnd || event->type() == QEvent::TouchCancel;
      cancel = event->type() == QEvent::TouchCancel;
    } else {
      auto* input = static_cast<QMouseEvent*>(event);
      // Android/Qt may synthesize mouse events after an accepted touch ends.
      // Our touch release already clicked the button; consume that second
      // sequence so destructive actions execute once.
      if (m_touchActive || (m_suppressMouse && m_clock.elapsed() < 500)) return true;
      m_suppressMouse = false;
      if (event->type() != QEvent::MouseMove && input->button() != Qt::LeftButton)
        return false;
      global = input->globalPos();
      begin = event->type() == QEvent::MouseButtonPress;
      end = event->type() == QEvent::MouseButtonRelease;
    }
    if (begin) {
      if (!m_widget->isEnabled()) return false;
      m_active = true;
      m_touchActive = touch;
      m_moved = false;
      m_origin = global;
      m_clock.start();
      m_scroll = nullptr;
      for (QWidget* parent = m_widget->parentWidget(); parent; parent = parent->parentWidget())
        if (parent->property("wrTouchScroll").toBool()) { m_scroll = parent; break; }
      if (!m_button && !m_combo && !m_scroll) {
        m_active = m_touchActive = false;
        return false;
      }
      if (m_button) m_button->setDown(true);
      if (m_scroll) QScroller::scroller(m_scroll)->handleInput(QScroller::InputPress,
          m_scroll->mapFromGlobal(global), 0);
    } else if (!m_active) return false;
    if ((global - m_origin).manhattanLength() > qMax(12, QApplication::startDragDistance()))
      m_moved = true;
    if (m_moved && m_button) m_button->setDown(false);
    if (m_scroll && !begin)
      QScroller::scroller(m_scroll)->handleInput(end ? QScroller::InputRelease : QScroller::InputMove,
          m_scroll->mapFromGlobal(global), m_clock.elapsed());
    if (end) {
      const bool click = (m_button || m_combo) && !cancel && !m_moved &&
          m_widget->isEnabled() &&
          m_widget->rect().contains(m_widget->mapFromGlobal(global));
      m_active = m_touchActive = false;
      if (m_button) m_button->setDown(false);
      if (touch) { m_suppressMouse = true; m_clock.restart(); }
      if (click) {
        if (m_button) m_button->click();
        else m_combo->showPopup();
      }
    }
    event->accept();
    return true;
  }
private:
  QPointer<QWidget> m_widget;
  QAbstractButton* m_button;
  QComboBox* m_combo;
  QPointer<QWidget> m_scroll;
  QPoint m_origin;
  QElapsedTimer m_clock;
  bool m_active = false, m_touchActive = false, m_moved = false;
  bool m_suppressMouse = false;
};

inline void OT_EnableAndroidChoiceScrolling(QComboBox* combo, QObject* owner) {
  if (combo->property("wrChoiceDrag").toBool()) return;
  combo->setProperty("wrChoiceDrag", true);
  new OT_AndroidButtonDragFilter(combo, owner);
}

inline void OT_EnableAndroidButton(wxButton* control, QObject* owner = nullptr) {
  auto* button = qobject_cast<QAbstractButton*>(control->GetHandle());
  if (!button || button->property("wrButtonDrag").toBool()) return;
  button->setProperty("wrButtonDrag", true);
  new OT_AndroidButtonDragFilter(button, owner);
}

// wxQt labels consume synthesized mouse drags before an ancestor's QScroller
// sees them. They have no tap action; forward their drags like button drags.
inline void OT_EnableAndroidLabelScrolling(wxWindow* label, QObject* owner = nullptr) {
  QWidget* widget = label->GetHandle();
  if (widget->property("wrLabelDrag").toBool()) return;
  widget->setProperty("wrLabelDrag", true);
  new OT_AndroidButtonDragFilter(widget, owner);
}

class OT_AndroidBackFilter : public QObject {
public:
  OT_AndroidBackFilter(QObject* owner, wxWindow* dialog, std::function<void()> action,
                      wxWindow* additionalTarget = nullptr)
      : QObject(owner), m_dialog(dialog), m_action(action),
        m_additionalTarget(additionalTarget) {
    qApp->installEventFilter(this);
  }

  ~OT_AndroidBackFilter() override {
    // The wx dialog owns this filter independently of Qt's deferred widgets.
    if (qApp) qApp->removeEventFilter(this);
  }

protected:
  bool eventFilter(QObject* target, QEvent* event) override {
    if (event->type() != QEvent::KeyPress &&
        event->type() != QEvent::KeyRelease) return false;
    const auto* key = static_cast<QKeyEvent*>(event);
    if (key->key() != Qt::Key_Back && key->key() != Qt::Key_Escape)
      return false;
    if (event->type() == QEvent::KeyRelease && m_consumedPress) {
      m_consumedPress = false;
      // Keep the sheet registered until Android has processed key-up. Hiding
      // on key-down makes the host see only its chart window on key-up and
      // also invoke its double-Back exit handling for this same gesture.
      m_action();
      return true;
    }
    if (!m_dialog->IsShown() || QApplication::activePopupWidget()) return false;
    QWidget* widget = qobject_cast<QWidget*>(target);
    if (!widget) widget = QApplication::activeWindow();
    if (!widget || (widget->window() != m_dialog->GetHandle()->window() &&
        (!m_additionalTarget || widget->window() !=
            m_additionalTarget->GetHandle()->window())))
      return false;
    if (event->type() == QEvent::KeyPress && !key->isAutoRepeat()) {
      m_consumedPress = true;
    }
    return true;
  }
private:
  wxWindow* m_dialog;
  std::function<void()> m_action;
  wxWeakRef<wxWindow> m_additionalTarget;
  bool m_consumedPress{false};
};

#endif
