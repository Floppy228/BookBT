local InputContainer = require("ui/widget/container/inputcontainer")
local Center = require("ui/widget/container/centercontainer")
local Frame = require("ui/widget/container/framecontainer")
local Group = require("ui/widget/verticalgroup")
local Span = require("ui/widget/verticalspan")
local Text = require("ui/widget/textwidget")
local Bar = require("ui/widget/progresswidget")
local Button = require("ui/widget/button")
local Font = require("ui/font")
local Screen = require("device").screen
local UI = require("ui/uimanager")
local BB = require("ffi/blitbuffer")
local Transfer = InputContainer:extend{modal=true}

local function human(n)
    local units = {"Б","КиБ","МиБ","ГиБ","ТиБ"}
    local i = 1
    while n >= 1024 and i < #units do n=n/1024; i=i+1 end
    return (i==1 and tostring(n) or string.format("%.1f",n)).." "..units[i]
end

function Transfer:init()
    local width = math.floor(Screen:getWidth()*0.76)
    local function label(s,size,bold)
        return Text:new{text=s,face=Font:getFace("cfont",size),bold=bold,max_width=width}
    end
    local function space(n) return Span:new{width=Screen:scaleBySize(n)} end
    self.bar = Bar:new{width=width,height=Screen:scaleBySize(12),percentage=0,
        fillcolor=BB.COLOR_BLACK,allow_mirroring=false}
    self.amount = label("Подготовка…",17)
    self.frame = Frame:new{
        background=BB.COLOR_WHITE,padding=Screen:scaleBySize(14),
        Group:new{align="center",
            label("BookBT",21,true),space(6),label(self.filename,18),space(14),
            self.bar,space(8),Center:new{
                dimen=require("ui/geometry"):new{w=width,h=Screen:scaleBySize(32)},self.amount},
            space(8),Button:new{text="Отменить приём",width=width,callback=self.cancel},
        },
    }
    self[1]=Center:new{dimen=Screen:getSize(),self.frame}
end

function Transfer:update(n,total)
    local ratio=total>0 and math.min(1,n/total) or 0
    local line=human(n).." принято"
    if total>0 then
        line=string.format("%d%%   ·   %s из %s",math.floor(100*ratio),human(n),human(total))
        if n==total then line="100%   ·   Сохранение…" end
    end
    self.bar:setPercentage(ratio)
    self.amount:setText(line)
    UI:setDirty(self,function() return "ui", self.frame.dimen end)
end

function Transfer:onCloseWidget()
    UI:setDirty(nil,function() return "ui",self.frame.dimen end)
end
return Transfer
