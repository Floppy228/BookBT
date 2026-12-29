local UI=require("ui/uimanager")
local Info=require("ui/widget/infomessage")
local Confirm=require("ui/widget/confirmbox")
local Plugin=require("ui/widget/container/widgetcontainer"):extend{name="bookbt",is_doc_only=false}
local dir="/mnt/us/koreader/plugins/bookbt.koplugin/"
local function read(n)
    local f=io.open(dir..n,"r")
    if f then local s=f:read("*l"); f:close(); return s end
end
local function flag(n)
    local f=io.open(dir..n,"w")
    if f then f:write("1");f:close() end
end
local function msg(s,timeout)
    UI:show(Info:new{text=s,timeout=timeout})
end
local text={
    STARTING="Запуск Bluetooth…",
    READY="На телефоне выбери файл → Поделиться → Bluetooth → BookBT Kindle.",
    PAIRED="Код подтверждён. Если телефон просит, выбери BookBT Kindle ещё раз.",
    RECEIVING="Идёт приём файла…",
}
local share=require("pluginshare")
local active=false
local preparing
-- ZenOS may still be polling btfd after the switch visually changes.
-- Only consult an already-loaded module. Never change its callbacks.
local function switching()
    for _,key in ipairs({"modules/menu/bluetooth/bluetooth","modules.menu.bluetooth.bluetooth","modules/menu/bluetooth"}) do
        local bt=package.loaded[key]
        if type(bt)=="table" and type(bt.isChanging)=="function" then
            local ok,busy=pcall(bt.isChanging)
            if ok and busy then return true end
        end
    end
    return false
end
local function stop()
    if preparing then
        local w=preparing
        preparing=nil
        UI:close(w)
    elseif active then flag("stop") end
end
function Plugin:onSuspend() stop() end
function Plugin:onCloseWidget() stop() end
local function startPanel(name)
    local widget=dofile(dir.."transfer.lua"):new{filename=name,cancel=stop}
    UI:show(widget)
    return widget
end
local function launch()
    if active then return end
    for _,n in ipairs({"yes","stop","finished","state"}) do os.remove(dir..n) end
    local formats={}
    local registry=require("document/documentregistry")
    for ext in pairs(registry:getExtensions()) do
        if ext:match("^[%w%.%+_%-]+$") and #ext<40 then formats[#formats+1]=ext:lower() end
    end
    table.sort(formats)
    local f=io.open(dir.."formats.txt","w")
    if not f then msg("Не удалось записать список форматов"); return end
    local ok=f:write(table.concat(formats,"\n"),"\n")
    if not f:close() or not ok or #formats==0 then msg("Не удалось получить форматы KOReader"); return end
    local oldPause=share.pause_auto_suspend
    share.pause_auto_suspend=true
    UI:preventStandby()
    active=true
    os.execute("cd "..dir.." && sh run.sh >bookbt.log 2>&1 </dev/null &")
    local notice
    local function clearNotice()
        if notice then
            local w=notice
            notice=nil
            w.dismiss_callback=nil
            UI:close(w)
        end
    end
    local function notify(line)
        clearNotice()
        notice=Info:new{text=line.."\n\nНе переключай Bluetooth. Коснись экрана для отмены.",
            dismiss_callback=function() notice=nil;stop() end}
        UI:show(notice)
    end
    notify(text.STARTING)
    local prev,dialog,panel,visualError
    local started=os.time()
    local function poll()
        local finished=read("finished")
        local s=read("state")
        if finished or (not s and os.time()-started>30) then
            clearNotice()
            active=false
            share.pause_auto_suspend=oldPause
            UI:allowStandby()
            if panel then UI:close(panel) end
            if dialog then UI:close(dialog) end
            local result=s or "Ошибка запуска"
            if result:find("^/mnt/us/") then
                result="Файл сохранён\n"..result:gsub("^/mnt/us/","")
            elseif result=="Stopped" then result="Приём отменён"
            elseif result=="Timeout" then result="Нет данных от телефона 150 секунд"
            elseif result=="Connection closed" then result="Телефон прервал передачу"
            elseif result=="Enable Bluetooth first" then result="Сначала включи Bluetooth в настройках Kindle"
            elseif result:match("^PROGRESS ") then result="Приём прерван. См. bookbt.log" end
            if finished=="2" then
                result=result.."\nBluetooth ещё запускается. Подожди несколько секунд перед переключением."
            elseif finished~="0" then result=result.."\nВозврат штатного Bluetooth не подтверждён. Перезагрузи Kindle." end
            msg(result)
            return
        end
        if s and prev~=s then
            prev=s
            if s~="STARTING" then clearNotice() end
            local code=s:match("^PAIR (%d+)$")
            local bytes,total,name=s:match("^PROGRESS (%d+) (%d+) (.+)$")
            if s:match("^/mnt/us/") then bytes,total,name="1","1",s:match("([^/]+)$") end
            if bytes and not visualError then
                local ok,err=pcall(function()
                    if not panel then panel=startPanel(name) end
                    panel:update(tonumber(bytes),tonumber(total))
                end)
                if not ok then
                    visualError=true
                    if panel then UI:close(panel);panel=nil end
                    require("logger").warn("BookBT progress:",err)
                    msg("Приём продолжается без индикатора",3)
                end
            elseif code then
                dialog=Confirm:new{
                    text="Сравни код с телефоном\n\n"..code.."\n\nРазрешить приём одного файла только при совпадении?",
                    ok_text="Совпадает",cancel_text="Отклонить",
                    ok_callback=function() dialog=nil;flag("yes") end,
                    cancel_callback=function() dialog=nil;flag("stop") end}
                UI:show(dialog)
            elseif text[s] and s~="STARTING" then notify(text[s]) end
        end
        UI:scheduleIn(0.6,poll)
    end
    UI:scheduleIn(0.35,poll)
end
local function prepare()
    if active or preparing then return end
    if not switching() then return launch() end
    local w
    w=Info:new{text="ZenOS переключает Bluetooth. BookBT дождётся завершения.\n\nКоснись экрана для отмены.",
        dismiss_callback=function() if preparing==w then preparing=nil end end}
    preparing=w
    UI:show(w)
    local tries=0
    local function check()
        if preparing~=w then return end
        tries=tries+1
        if switching() then
            if tries<100 then UI:scheduleIn(0.5,check);return end
            stop()
            msg("ZenOS ещё переключает Bluetooth. Повтори запуск после завершения.")
            return
        end
        stop()
        launch()
    end
    UI:scheduleIn(0.5,check)
end
function Plugin:init() self.ui.menu:registerToMainMenu(self) end
function Plugin:addToMainMenu(menu)
    menu.bookbt={text="BookBT · Приём файлов",sorting_hint="tools",callback=function()
        if active or preparing then stop();return end
        UI:show(Confirm:new{
            text="Принять один файл KOReader по Bluetooth? Штатный Bluetooth временно отключится. Не подключай USB до завершения. Если 150 секунд нет данных, приём остановится.",
            ok_text="Начать",ok_callback=prepare})
    end}
end
return Plugin

