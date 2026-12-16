--[[ Copyright (c) 2026 HCorsixTH contributors

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE. --]]

--! License and open-source notices window, opened from the main menu.
class "UILicense" (UIResizable)

---@type UILicense
local UILicense = _G["UILicense"]

local col = {
  bg = Colours.PanelDefault,
  button = Colours.PanelDefault,
  title = Colours.Title,
  caption = Colours.Caption,
  text_bg = Colours.HotkeyBox,
}

local WINDOW_WIDTH = 760
local WINDOW_HEIGHT = 470

local TITLE_X = 300
local TITLE_Y = 15
local TITLE_W = 160
local TITLE_H = 20

-- Sunken box holding the scrollable license text.
local BOX_X = 20
local BOX_Y = 46
local BOX_W = 688
local BOX_H = 356

local TEXT_PAD = 10
local TXT_X = BOX_X + TEXT_PAD
local TXT_Y = BOX_Y + TEXT_PAD
local TXT_W = BOX_W - 2 * TEXT_PAD
local TXT_H = BOX_H - 2 * TEXT_PAD

local SCROLLBAR_X = 716
local SCROLLBAR_Y = BOX_Y + 4
local SCROLLBAR_W = 24
local SCROLLBAR_H = BOX_H - 8

local CLOSE_X = 240
local CLOSE_Y = 414
local CLOSE_W = 280
local CLOSE_H = 40

function UILicense:UILicense(ui)
  self:UIResizable(ui, WINDOW_WIDTH, WINDOW_HEIGHT, col.bg)

  local app = ui.app
  self.modal_class = "main menu"
  self.on_top = true
  self.esc_closes = true
  self.resizable = false
  self:setDefaultPosition(0.5, 0.5)
  self.default_button_sound = "selectx.wav"
  self.app = app

  self:addBevelPanel(TITLE_X, TITLE_Y, TITLE_W, TITLE_H, col.title)
    :setLabel(_S.license_window.caption).lowered = true

  self:addBevelPanel(BOX_X, BOX_Y, BOX_W, BOX_H, col.text_bg).lowered = true

  self.scroll_offset = 0
  self.max_scroll = 0
  self.scrollbar = self:addColourPanel(SCROLLBAR_X, SCROLLBAR_Y, SCROLLBAR_W, SCROLLBAR_H,
      col.caption.red, col.caption.green, col.caption.blue)
    :makeScrollbar(col.title, --[[persistable:license_scrollbar_callback]] function()
      self:scrollbarMoved()
    end, 1, 1, 1, 1)

  self:addBevelPanel(CLOSE_X, CLOSE_Y, CLOSE_W, CLOSE_H, col.button)
    :setLabel(_S.license_window.close)
    :makeButton(0, 0, CLOSE_W, CLOSE_H, nil, self.close)
    :setTooltip(_S.tooltip.license_window.close)

  self.text = _S.license_window.text
  -- drawWrapped treats "//" as a forced line break and drops the slashes,
  -- so keep URL double slashes intact by separating them with a zero-width space.
  self.display_text = self.text:gsub("//", "/\226\128\139/")
  self.text_font = app.gfx:loadFontAndSpriteTable("QData", "Font01V", nil, nil, {
    ttf_color = { red = 255, green = 255, blue = 255 },
    ttf_shadow = true,
    apply_ui_scale = true,
  })
  self:updateTextLayout()
end

function UILicense:close()
  UIResizable.close(self)
  self.ui:addWindow(UIMainMenu(self.ui))
end

function UILicense:updateTextLayout()
  local s = TheApp.config.ui_scale
  local text_w_px = TXT_W * s
  local view_h_px = TXT_H * s
  local _, text_h_px, total_rows = self.text_font:sizeOf(self.display_text, text_w_px)
  local rows = math.max(1, total_rows or 0)
  local text_height = math.max(0, text_h_px or 0)
  local avg_row_h = math.max(1, text_height / rows)
  local visible_rows = math.max(1, math.min(rows, math.floor(view_h_px / avg_row_h)))

  self.text_w_px = text_w_px
  self.max_scroll = math.max(0, text_height - view_h_px)
  self.scrollbar:setRange(1, rows, visible_rows, 1)
  self:scrollbarMoved()
end

function UILicense:scrollbarMoved()
  local bar = self.scrollbar
  local min_value = bar.min_value
  local max_value = math.max(min_value, bar.max_value - bar.page_size + 1)
  if self.max_scroll <= 0 or max_value <= min_value then
    self.scroll_offset = 0
    return
  end
  local value = math.max(min_value, math.min(max_value, bar.value))
  self.scroll_offset = math.floor((value - min_value) * self.max_scroll / (max_value - min_value) + 0.5)
end

function UILicense:draw(canvas, x, y)
  UIResizable.draw(self, canvas, x, y)

  local s = TheApp.config.ui_scale
  x, y = self.x * s + x, self.y * s + y

  local view_x = x + TXT_X * s
  local view_y = y + TXT_Y * s
  canvas:pushClip(view_x, view_y, TXT_W * s, TXT_H * s)
  self.text_font:drawWrapped(canvas, self.display_text, view_x, view_y - self.scroll_offset, self.text_w_px, "left")
  canvas:popClip()
end

function UILicense:onMouseWheel(x, y)
  if y == 0 then
    return false
  end
  local bar = self.scrollbar
  if not self:hitTest(self.cursor_x, self.cursor_y) or not (bar and bar.enabled) then
    return false
  end
  local max_value = math.max(bar.min_value, bar.max_value - bar.page_size + 1)
  local new_value = math.max(bar.min_value, math.min(max_value, bar.value - y))
  if new_value ~= bar.value then
    bar:setRange(bar.min_value, bar.max_value, bar.page_size, new_value)
    bar.callback()
  end
  return true
end
