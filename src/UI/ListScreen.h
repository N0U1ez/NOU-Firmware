// Generic scrolling list whose rows are (re)built at run time. Used by almost every settings
// page and tool: derive, implement rebuild() and onItem().
#pragma once
#include <stdint.h>
#include <vector>

#include "Core/Screen.h"
#include "UI/ListNav.h"

class ListScreen : public Screen {
 public:
  enum : uint8_t {
    kLiDisabled = 1,   // shown dimmed, Select does nothing
    kLiHeader = 2,     // section caption, cannot be selected
    kLiChevron = 4,    // ">" at the right edge (opens something)
    kLiCheck = 8,      // check mark at the right edge (current choice)
    kLiDim = 16,       // secondary colour for the label
    kLiSwatch = 32,    // coloured dot at the right edge (colour = Item::color)
  };

  explicit ListScreen(const char* title) : title_(title) {}
  const char* title() const override { return title_; }
  void onEnter(AppContext& ctx) override;
  void onResume(AppContext& ctx) override;
  void onInput(AppContext& ctx, Key key) override;
  bool onTick(AppContext& ctx, uint32_t nowMs) override;
  void onDraw(AppContext& ctx) override;

 protected:
  struct Item {
    char label[40];
    char value[24];
    int32_t tag;
    uint8_t flags;
    uint16_t color;
  };
  virtual void rebuild(AppContext& ctx) = 0;          // fill the list with clear()/add()
  virtual void onItem(AppContext& ctx, int index) = 0;
  virtual const char* hint() const { return nullptr; }
  virtual void onBack(AppContext& ctx);               // default: leave the screen

  void clear() { items_.clear(); }
  void add(const char* label, const char* value, int32_t tag, uint8_t flags = 0, uint16_t color = 0);
  int count() const { return (int)items_.size(); }
  const Item& at(int i) const { return items_[(size_t)i]; }
  int selected() const { return nav_.selected(); }
  void select(int index) { nav_.select(index); }
  void rebuildKeepSelection(AppContext& ctx);

 private:
  void finishBuild(AppContext& ctx, int keep);
  int rowHeight(const AppContext& ctx) const;
  int step(int from, int dir) const;                  // next selectable row or `from`
  const char* title_;
  std::vector<Item> items_;
  ListNav nav_;
};
