import gi,time,sys,os
gi.require_version('IBus','1.0')
from gi.repository import IBus,GLib,Gio
IBus.init()
b=IBus.Bus()
assert b.is_connected()
c=b.create_input_context('local-pinyin-check')
c.set_capabilities(1+2+4+8+16)
def wait(ms):
 l=GLib.MainLoop(); GLib.timeout_add(ms,l.quit); l.run()
def lookup(c,t,v):
 global result
 if v:result=[t.get_candidate(i).get_text() for i in range(min(5,t.get_number_of_candidates()))]
c.connect('update-lookup-table',lookup)
c.focus_in();wait(150);print(b.set_global_engine('personal-pinyin'));wait(400)
print(c.get_engine().get_name())
assert c.get_engine().get_name()=='personal-pinyin'
import re
commits=[]
c.connect('commit-text',lambda c,t:commits.append(t.get_text()))
for code,pattern in [('d','的'),('di','第'),('sy','试验'),('test','测试'),('shi','是'),('sj',r'\d{4}-\d\d-\d\d \d\d:\d\d:\d\d'),('sjc',r'\d{10}')]:
    c.reset()
    wait(30)
    commits.clear()
    for key in code:
        c.process_key_event(ord(key),0,0)
    wait(50)
    c.process_key_event(32,0,0)
    wait(50)
    assert len(commits)==1 and re.fullmatch(pattern,commits[0]),(code,commits)
    print(code,'OK')
# Check strict spelling against common wrong-family characters.
for code,wrong in [('zi','知只之指'),('zhi','子字自紫'),('ci','吃迟持池'),('chi','词次此刺'),('si','是时事市'),('shi','四死思丝')]:
    c.reset()
    wait(30)
    result=[]
    for key in code:
        c.process_key_event(ord(key),0,0)
    wait(70)
    assert result and not set(result).intersection(wrong),(code,result)
    print(code,'OK')
