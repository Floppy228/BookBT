local lib={}
function lib:extend(t) return setmetatable(t,{__index=self}) end
function lib:new(t) local obj=self:extend(t);if obj.init then obj:init() end;return obj end
function lib:show(t) shown=t end
function lib:close(t) if t.onCloseWidget then t:onCloseWidget() end end
function lib:scheduleIn(_,cb) nextPoll=cb end
function lib:preventStandby() awake=true end
function lib:allowStandby() awake=false end
function lib:getExtensions()return {pdf={},epub={},["fb2.zip"]={}} end
function lib:getFace()return {} end
function lib:getSize()return {w=1200,h=1600} end
function lib:scaleBySize(n)return n end
function lib:getWidth()return 1200 end
function lib:setPercentage(n)self.percentage=n end
function lib:setText(t)self.text=t end
function lib:setDirty()end
lib.screen=lib
require=function()return lib end
local files={}
os.remove=function(path)files[path:match("([^/]+)$")]=nil end
os.execute=function()return 0 end
io.open=function(p,m)
 local n=p:match("([^/]+)$")
 if m=="r" and not files[n] then return end
 return {close=function()return true end,read=function()return files[n]end, write=function(_,v)files[n]=v;return true end}
end
local load=dofile
dofile=function(path)return load("bookbt.koplugin/"..path:match("([^/]+)$")) end
local p=dofile("main.lua")
local m={};p:addToMainMenu(m)
assert(m.bookbt.sorting_hint=="tools")
m.bookbt.callback();shown.ok_callback()
assert(files["formats.txt"]=="epub\nfb2.zip\npdf" and awake)
files.state="READY"; nextPoll()
files.state="PAIR 034567"; nextPoll()
assert(shown.text:find("034567") and not files.yes)
shown.ok_callback();assert(files.yes)
files.state="PROGRESS 1000 4000 Книга.pdf";nextPoll()
assert(shown.filename=="Книга.pdf" and shown.bar.percentage==0.25)
files.state="PROGRESS 3000 4000 Книга.pdf";nextPoll()
assert(shown.amount.text:find("75%%"))
files.state="/mnt/us/documents/Книга.pdf";files.finished="0";nextPoll()
assert(shown.text:find("Книга.pdf") and not awake)
m.bookbt.callback();shown.ok_callback()
files.state="PROGRESS 100 0 A.pdf";nextPoll()
assert(shown.amount.text:find("принято"))
shown.cancel();assert(files.stop)
files.state="Stopped";files.finished="0";nextPoll()
assert(not awake and shown.text:find("отменён"))
print("UI PASS")
local busy=true
package.loaded["modules/menu/bluetooth/bluetooth"]={isChanging=function()return busy end}
m.bookbt.callback();shown.ok_callback()
assert(not awake and shown.text:find("ZenOS"))
nextPoll();assert(not awake)
shown.dismiss_callback();busy=false;nextPoll();assert(not awake)
busy=true
m.bookbt.callback();shown.ok_callback()
busy=false;nextPoll();assert(awake)
files.state="READY";nextPoll()
assert(shown.dismiss_callback)
files.state="PAIR 123456";nextPoll()
shown.cancel_callback();assert(files.stop and not files.yes)
files.state="Stopped";files.finished="2";nextPoll()
assert(not awake and shown.text:find("Bluetooth ещё"))
m.bookbt.callback();shown.ok_callback()
assert(awake and not files.stop and not files.yes)
files.state="READY";nextPoll();shown.dismiss_callback();assert(files.stop)
files.state="Stopped";files.finished="0";nextPoll();assert(not awake)
print("ZenOS wait, abort, reject, restart PASS")
