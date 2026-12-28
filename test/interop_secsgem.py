"""독립적으로 개발된 공개 라이브러리 secsgem(LGPL, 시험에만 사용)을 고객사 서버 역할로 두고 GemDriver.exe(또는 GemDriver.dll)와 C/C++/C# 예제를 함께 시험한다.
사용: python interop_secsgem.py <예제 실행 파일> [C 집중 시험 실행 파일] [dll]   dll을 붙이면 예제 안에서 GemDriver.dll로 돌린다   (pip install secsgem==0.3.0 필요)"""
import sys,os,json,time,subprocess,tempfile,shutil,socket,logging,threading,queue
import secsgem.hsms,secsgem.gem,secsgem.common
from secsgem.hsms.stream_function_header import HsmsStreamFunctionHeader
from secsgem.hsms.message import HsmsMessage
logging.disable(logging.CRITICAL); dll=sys.argv[-1]=='dll'; sys.argv=sys.argv[:-1] if dll else sys.argv; sys.argv[1:]=[os.path.abspath(x) for x in sys.argv[1:]]; sys.stdout.reconfigure(encoding='utf-8'); root=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'); res=[]
def ck(n,ok,i=''): res.append(bool(ok)); print('PASS' if ok else 'FAIL',n,i,flush=True)
def free():
    s=socket.socket(); s.bind(('127.0.0.1',0)); p=s.getsockname()[1]; s.close(); return p
def until(f,t=6):
    e=time.time()+t
    while time.time()<e:
        if f(): return True
        time.sleep(.02)
    return False
tmp=tempfile.mkdtemp(prefix='gemiop_'); cfg=json.load(open(os.path.join(root,'config','gem_config.json'),encoding='utf8')); port,api=free(),free()
cfg.update(ip='127.0.0.1',port=port,apiPort=api,linktest=2); cp=os.path.join(tmp,'gem_config.json'); json.dump(cfg,open(cp,'w',encoding='utf8'))
start=lambda:None if dll else subprocess.Popen([os.path.join(root,'bin','GemDriver.exe'),cp],stdout=subprocess.DEVNULL,stderr=subprocess.STDOUT); run=lambda:subprocess.Popen([sys.argv[1],cp if dll else str(api)],stdout=out)
drv=start(); app=None; h=None; out=open(os.devnull,'wb')
try:
    def up():
        try: socket.create_connection(('127.0.0.1',api),1).close(); return True
        except OSError: return False
    dll or ck('GemDriver.exe 시작',until(up)); print('INFO 예제:',os.path.relpath(sys.argv[1],root),'(GemDriver.dll)' if dll else ''); out=open(os.path.join(tmp,'app.txt'),'wb'); app=run()
    st=secsgem.hsms.HsmsSettings(address='127.0.0.1',port=port,connect_mode=secsgem.hsms.HsmsConnectMode.ACTIVE,device_type=secsgem.common.DeviceType.HOST,session_id=1); st.timeouts.t3=5; st.timeouts.t5=1
    h=secsgem.gem.GemHostHandler(st); F=h.stream_function; ev=[];al=[];maps=[]; dec=lambda m:st.streams_functions.decode(m).get()
    h.register_stream_function(6,11,lambda hd,m:(ev.append(dec(m)),hd.send_response(F(6,12)(0),m.header.system)))
    h.register_stream_function(5,1,lambda hd,m:(al.append(dec(m)),hd.send_response(F(5,2)(0),m.header.system)))
    def on14(hd,m): maps.append(dec(m)); hd.protocol.send_message(HsmsMessage(HsmsStreamFunctionHeader(m.header.system,14,4,False,1),bytes.fromhex('0102 0100 0102 a50100 0100'.replace(' ',''))))
    h.register_stream_function(14,3,on14)
    def rq(f): m=h.send_and_waitfor_response(f); return dec(m) if m else None
    h.enable(); ck('접속·통신 확립',h.waitfor_communicating(8))
    ck('S1F3 상태 조회',rq(F(1,3)([4,14,15]))==[5,'MODEL','1.0']); ck('S2F35/S2F33 초기화',rq(F(2,33)({'DATAID':1,'DATA':[]}))==0)
    ck('S2F33 보고 정의',rq(F(2,33)({'DATAID':1,'DATA':[{'RPTID':1000,'VID':[1001,1101]}]}))==0); ck('S2F35 연결',rq(F(2,35)({'DATAID':1,'DATA':[{'CEID':1000,'RPTID':[1000]}]}))==0); ck('S2F37 켜기',rq(F(2,37)({'CEED':True,'CEID':[1000]}))==0)
    ck('예제: 알람 발생·해제 도착',until(lambda:len(al)>=2) and [a['ALCD'] for a in al[:2]]==[0x81,0x01],al[:2]); ck('예제: 맵 올리기 도착',until(lambda:maps) and maps[0]['OBJTYPE']=='StripMap')
    r=rq(F(2,41)({'RCMD':'START','PARAMS':[{'CPNAME':'LOTID','CPVAL':'LOT-77'}]})); ck('원격 명령 → 예제가 수락',r and r['HCACK']==0,r); ck('예제가 보낸 이벤트',until(lambda:ev) and ev[0]['CEID']==1000 and ev[0]['RPT'][0]['V']==['LOT-77','STRIP-001'],ev[:1])
    ck('S7F3 레시피',rq(F(7,3)({'PPID':'RCP_A','PPBODY':b'\x00\x01\x02'}))==0); ck('S7F19 목록',rq(F(7,19)())==['RCP_A']); r=rq(F(7,5)('RCP_A')); ck('S7F5 내용',r and bytes(r['PPBODY'])==b'\x00\x01\x02',r)
    ck('S2F17 시계',len(rq(F(2,17)()))==16); ck('S5F5 알람 목록',len(rq(F(5,5)([]))or[])==1)
    time.sleep(5); ck('Linktest 5초 유지',rq(F(1,3)([4]))==[5])
    h.disable(); time.sleep(.5); h.enable(); ck('끊었다가 재접속',h.waitfor_communicating(15)); ck('재접속 뒤 조회',rq(F(1,3)([4]))==[5]); 
    if dll: os.mkdir(os.path.join(tmp,'c')); json.dump(dict(cfg,port=0),open(os.path.join(tmp,'c','gem_config.json'),'w',encoding='utf8')) # C 집중 시험은 드라이버를 따로 하나 더 띄운다
    if len(sys.argv)>2: c=subprocess.run([sys.argv[2],os.path.join(tmp,'c','gem_config.json') if dll else str(api)],capture_output=True,timeout=50); print(c.stdout.decode('utf8','replace').strip()); ck('C 집중 시험',c.returncode==0)
    ui=os.path.join(os.path.dirname(sys.argv[1]),'client_ui_test.exe' if 'sample_cs' in sys.argv[1] else 'client_cpp_test.exe')
    if 'sample_c.' not in sys.argv[1] and 'sample_c_dll' not in sys.argv[1] and os.path.exists(ui): # C++, C# 연결 코드를 화면 프로그램처럼 쓰는 시험. 드라이버를 따로 하나 더 띄운다
        t=os.path.join(tmp,'ui'); os.mkdir(t); p2=free(); c2=os.path.join(t,'gem_config.json'); json.dump(dict(cfg,port=0,apiPort=p2),open(c2,'w',encoding='utf8')); d2=None if dll else subprocess.Popen([os.path.join(root,'bin','GemDriver.exe'),c2],stdout=subprocess.DEVNULL,stderr=subprocess.STDOUT)
        c=subprocess.run([ui,c2 if dll else str(p2)],capture_output=True,timeout=60); print(c.stdout.decode('utf8','replace').strip()); ck('화면 프로그램 시험',c.returncode==0,c.returncode); d2 and (d2.kill(),d2.wait())
    if dll: app.kill(); app.wait(); time.sleep(.5); ev.clear(); app=run(); time.sleep(1); ck('장비 프로그램 강제 종료 후 재시작',app.poll() is None)
    else: drv.kill(); drv.wait(); time.sleep(.5); ev.clear(); drv=start(); ck('GemDriver.exe 강제 종료 후 재시작',until(up))
    def again():
        try: r=rq(F(2,41)({'RCMD':'START','PARAMS':[{'CPNAME':'LOTID','CPVAL':'LOT-88'}]})); return r and r['HCACK']==0
        except Exception: return False
    ck('다시 온라인이 되어 명령 수락' if dll else '예제가 스스로 다시 붙어 명령 수락',until(again,20)); ck('재시작 뒤 보고 설정 유지, 이벤트 도착',until(lambda:ev) and ev[0]['RPT'][0]['V'][0]=='LOT-88',ev[:1])
    if dll and 'sample_c_dll' not in sys.argv[1]: # DLL이 없거나 비트 수가 다르거나 엉뚱한 파일이면 이유를 알려 주고 끝난다. C 예제는 링크할 때 정해지므로 Windows가 알려 준다
        here=os.path.dirname(sys.argv[1]); other=os.path.join(here,'..','x86' if os.path.basename(here)=='x64' else 'x64','GemDriver.dll'); t=os.path.join(tmp,'bad'); os.mkdir(t); exe=shutil.copy(sys.argv[1],t)
        for n,src,want in (('없을 때',None,'GemDriver.dll'),('비트 수가 다를 때',other,'비트 수'),('다른 파일일 때',os.path.join(os.environ['WINDIR'],'System32' if '64' in os.path.basename(here) else 'SysWOW64','version.dll'),'GemDriver.dll')):
            if src and not os.path.exists(src): print('INFO 건너뜀:',src); continue
            if src: shutil.copyfile(src,os.path.join(t,'GemDriver.dll'))
            c=subprocess.run([exe,cp],capture_output=True,timeout=20); o=c.stdout.decode('utf8','replace').strip(); ck('GemDriver.dll이 '+n+' 이유를 알려 줌',c.returncode==2 and '시작 실패' in o and want in o,o)
    h.send_stream_function(F(10,3)({'TID':0,'TEXT':'QUIT'})) # 이 라이브러리는 S10F3을 응답 불필요로 보낸다
    ck('S10F3 → 예제가 받고 정상 종료',until(lambda:app.poll() is not None,60) and app.returncode==0,app.poll())
    print(open(os.path.join(tmp,'app.txt'),encoding='utf8',errors='replace').read(),flush=True)
finally:
    for p in (app,drv):
        if p and p.poll() is None: p.kill(); p.wait()
    out.close(); shutil.rmtree(tmp,ignore_errors=True)
print('== interop'+(' dll' if dll else '')+': %d 통과, %d 실패'%(sum(res),len(res)-sum(res)),flush=True); os._exit(0 if all(res) else 1)
