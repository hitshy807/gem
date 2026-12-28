"""독립적으로 개발된 공개 라이브러리 secsgem(LGPL, 시험에만 사용)을 고객사 서버 역할로 두고, GEM300 설정의 GemDriver.exe(또는 GemDriver.dll)와 C/C++/C# GEM300 예제를 함께 시험한다.
라이브러리에 없는 메시지(S3, S14F9, S16)는 구조를 손으로 만들고, 값의 변환과 통신은 라이브러리가 한다.
사용: python interop_gem300.py <GEM300 예제 실행 파일> [hsms|secs1] [dll]   dll을 붙이면 예제 안에서 GemDriver.dll로 돌린다   (pip install secsgem==0.3.0 필요, secs1 은 직렬 통신 규약을 TCP 위에서)"""
import sys,os,json,time,subprocess,tempfile,shutil,socket,logging
import secsgem.hsms,secsgem.secsitcp,secsgem.gem,secsgem.common
from secsgem.secs.variables import String,U1,U2,U4,Boolean,Binary,F4
from secsgem.secs.data_items import V
from secsgem.secs.functions import SecsStreamFunction
logging.disable(logging.CRITICAL); sys.stdout.reconfigure(encoding='utf-8'); root=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..')); sample=os.path.abspath(sys.argv[1]); serial='secs1' in sys.argv[2:]; dll='dll' in sys.argv[2:]; res=[]
def ck(n,ok,i=''): res.append(bool(ok)); print('PASS' if ok else 'FAIL',n,'' if ok and len(str(i))>150 else i,flush=True)
def free():
    s=socket.socket(); s.bind(('127.0.0.1',0)); p=s.getsockname()[1]; s.close(); return p
def until(f,t=15):
    e=time.time()+t
    while time.time()<e:
        if f(): return True
        time.sleep(.02)
    return False
if serial: # 라이브러리의 TCP 대기 코드는 Windows에서 대기 소켓을 shutdown 하다가 죽어 재접속을 못 받는다. 그 오류만 넘긴다
    import secsgem.common.tcp_server_connection as tsc
    class Sock(socket.socket):
        def shutdown(s,how):
            try: super().shutdown(how)
            except OSError: pass
    tsc.socket=type('socket_',(),dict(vars(socket),socket=Sock))
    # 라이브러리의 직렬 수신에는 규약의 제한 시간(T1, T2)이 없어, 상대가 통신 도중에 죽으면 수신 스레드가 남아 재접속 뒤의 데이터를 가로챈다. 여기서 1.5초를 넣어 준다
    from secsgem.common.byte_queue import ByteQueue
    from secsgem.common.block_send_info import BlockSendInfo,BlockSendResult
    def wait_for(s,size=1,peek=False):
        with s._buffer_lock:
            if not s._buffer_lock.wait_for(lambda:len(s._buffer)>=size,1.5): raise TimeoutError('직렬 수신 제한 시간')
        return s.peek(size) if peek else s.pop(size)
    ByteQueue.wait_for=wait_for; BlockSendInfo.wait=lambda s:s._result_trigger.wait(5) and s._result==BlockSendResult.SENT_OK
# ---- 손으로 만드는 메시지 ----
def L(*x): x=list(x); assert len(x)<256; return bytes([1,len(x)])+b''.join(x)
A=lambda s:String(s).encode(); N1=lambda v:U1(v).encode(); N4=lambda v:U4(v).encode(); BO=lambda v:Boolean(v).encode(); BI=lambda v:Binary(v).encode()
class Raw:
    def __init__(s,st,fn,body,w=True): s.stream,s.function,s.body,s.is_reply_required=st,fn,body,w
    def encode(s): return s.body
def dec(b):
    if not b: return None
    v=V(); v.decode(b); return v.get()
tmp=tempfile.mkdtemp(prefix='gem300iop_'); cfg=json.load(open(os.path.join(root,'config','gem_config_gem300.json'),encoding='utf8')); port,api=free(),free()
cfg.update(ip='127.0.0.1',port=port,apiPort=api,linktest=2)
if serial: cfg.update(transport='secs1',comPort='tcp:127.0.0.1:%d'%port,t2=2)
cp=os.path.join(tmp,'gem_config.json'); json.dump(cfg,open(cp,'w',encoding='utf8')); exe=os.path.join(root,'bin','GemDriver.exe')
ids={(r[0],r[2]):int(r[1]) for r in (l.split(',') for l in subprocess.run([exe,'--list',cp],capture_output=True).stdout.decode('utf8').splitlines()[1:]) if len(r)>2}; VAR=lambda n:ids['변수',n]; EV={v:k[1] for k,v in ids.items() if k[0]=='이벤트'}
start=lambda:subprocess.Popen([exe,cp],stdout=subprocess.DEVNULL,stderr=subprocess.STDOUT); run=lambda:subprocess.Popen([sample,cp if dll else str(api)],stdout=out); drv=app=h=None; out=open(os.path.join(tmp,'app.txt'),'wb')
WANT=['CarrierID','PortID','CarrierReason','SlotMap','PRJobID','PRJobState','CtrlJobID','CtrlJobState','SubstID','SubstLocID','SubstState','SubstProcState','PortTransferState']
try:
    opt=dict(address='127.0.0.1',port=port,device_type=secsgem.common.DeviceType.HOST,session_id=1)
    st=secsgem.secsitcp.SecsITcpSettings(connect_mode=secsgem.secsitcp.SecsITcpConnectMode.SERVER,**opt) if serial else secsgem.hsms.HsmsSettings(connect_mode=secsgem.hsms.HsmsConnectMode.ACTIVE,**opt); st.timeouts.t3=10
    if not serial: st.timeouts.t5=1
    h=secsgem.gem.GemHostHandler(st); F=h.stream_function; ev=[]; verified=[]; lib=lambda m:st.streams_functions.decode(m).get()
    def on11(hd,m): d=lib(m); hd.send_response(F(6,12)(0),m.header.system); ev.append((EV[d['CEID']],dict(zip(WANT,d['RPT'][0]['V'])) if d['RPT'] else {}))
    h.register_stream_function(6,11,on11); h.register_stream_function(6,5,lambda hd,m:hd.send_response(F(6,6)(0),m.header.system)); h.register_stream_function(7,27,lambda hd,m:(verified.append(dec(m.data)),hd.protocol.send_response(Raw(7,28,b'',False),m.header.system)))
    for s_,f_ in ((3,18),(3,30),(7,24),(7,26),(7,27),(14,10),(14,20),(16,6),(16,12),(16,16),(16,20),(16,28)): st.streams_functions.update(type('S%dF%d'%(s_,f_),(SecsStreamFunction,),dict(_stream=s_,_function=f_,_data_format=V))) # 라이브러리는 모르는 메시지의 답을 버리므로 이름만 등록해 둔다
    if serial: h.enable()
    if dll: app=run()
    else: drv=start()
    def up():
        try: socket.create_connection(('127.0.0.1',api),1).close(); return True
        except OSError: return False
    dll or ck('GemDriver.exe 시작(GEM300 설정, %s)'%('직렬 규약' if serial else 'HSMS'),until(up)); print('INFO 예제:',os.path.relpath(sample,root),'(GemDriver.dll)' if dll else '')
    if not serial: h.enable()
    ck('접속·통신 확립',h.waitfor_communicating(15))
    def rq(f): m=h.send_and_waitfor_response(f); return lib(m) if m else None
    def online(): # 온라인이 되기 전에는 장비가 S1F0(거래 취소)으로 답하는데, 이 라이브러리는 그것을 풀지 못하고 예외를 낸다
        try: return rq(F(1,3)([VAR('ControlState')]))==[5]
        except ValueError: return False
    def raw(s,f,b=b''): m=h.protocol.send_and_waitfor_response(Raw(s,f,b)); return ('S%dF%d'%(m.header.stream,m.header.function),dec(m.data)) if m else None
    seen=lambda n,frm=0,**k:[i for i,(e,v) in enumerate(ev) if i>=frm and e==n and all(v.get(a)==b for a,b in k.items())]
    names=lambda pre,frm=0:[e for e,v in ev[frm:] if e.startswith(pre)]
    say=lambda t:h.send_stream_function(F(10,3)({'TID':0,'TEXT':t}))
    until(online); ck('보고 정의·연결·켜기(전체 이벤트 %d개)'%len(EV),[rq(F(2,33)({'DATAID':1,'DATA':[]})),rq(F(2,33)({'DATAID':1,'DATA':[{'RPTID':1,'VID':[VAR(n) for n in WANT]}]})),rq(F(2,35)({'DATAID':1,'DATA':[{'CEID':i,'RPTID':[1]} for i in EV]})),rq(F(2,37)({'CEED':True,'CEID':[]}))]==[0]*4)
    ck('S7F3 레시피',rq(F(7,3)({'PPID':'RCP_A','PPBODY':b'\x01\x02'}))==0)
    ack=lambda:raw(10,3,L(BI(0),A('HI')))[1]
    if not dll: r=ack(); app=run(); ck('예제가 붙기 전에는 S10F3에 2(표시할 곳 없음), 붙으면 0',r==2 and until(lambda:ack()==0),r)
    # ---- 1) 서버가 예약한 캐리어, 프로세스 잡 2개, 자동 시작 ----
    smap=L(A('SlotMap'),L(*[N1(x) for x in (3,3,1,3,3)])); cont=L(A('ContentMap'),L(*[L(A('LOT1' if w else ''),A(w)) for w in ('W1','W2','','W4','W5')]))
    r=raw(3,17,L(N4(1),A('Bind'),A('CAR1'),N1(1),L(smap,cont))); ck('S3F17 캐리어 예약(Bind)',r==('S3F18',[0,[]]),r); say('LOAD 1 CAR1 33133'); ck('예제가 캐리어를 올림 → 번호와 슬롯을 장비가 확인',until(lambda:seen('CarrierSlotMapNotReadToSlotMapVerificationOK',CarrierID='CAR1')),names('Carrier'))
    ck('  기판 4장 등록(서버가 준 번호)',until(lambda:len(seen('SubstNoStateToAtSource'))==4) and [ev[i][1]['SubstID'] for i in seen('SubstNoStateToAtSource')]==['W1','W2','W4','W5'])
    pj=lambda n,car,slots,auto=True,rcp='RCP_A':L(A(n),BI(13),L(*[L(A(c),L(*[N1(x) for x in slots])) for c in car]),L(N1(1),A(rcp),L()),BO(auto),L())
    cj=lambda n,jobs,auto=True:L(A(''),A('ControlJob'),L(L(A('ObjID'),A(n)),L(A('CarrierInputSpec'),L()),L(A('MtrlOutSpec'),L()),L(A('ProcessingCtrlSpec'),L(*[L(A(x),L(),L()) for x in jobs])),L(A('ProcessOrderMgmt'),N1(1)),L(A('StartMethod'),BO(auto))))
    r=raw(16,15,L(N4(1),L(pj('PJ1',['CAR1'],[1,2]),pj('PJ2',['CAR1'],[4,5])))); ck('S16F15 프로세스 잡 2개 → 예제가 수락',r[0]=='S16F16' and r[1][0]==['PJ1','PJ2'] and r[1][1][0]==True,r)
    r=raw(16,15,L(N4(1),L(pj('PJX',['A','B','C'],[1])))); ck('예제가 거절하면 이유가 서버까지 전달',r[1][1][0]==False and r[1][1][1][0][1].endswith('TOO MANY CARRIERS'),r)
    r=raw(14,9,cj('CJ1',['PJ1','PJ2'])); ck('S14F9 컨트롤 잡',r[0]=='S14F10' and r[1][2][0]==0 and 'CJ1' in r[1][0],r); ck('두 잡 모두 끝나고 컨트롤 잡 완료',until(lambda:seen('CJCompletedToNoState',CtrlJobID='CJ1'),30),names('CJ'))
    one=['PJNoStateToQueued','PJQueuedToSettingUp','PJSettingUpToProcessing','PJProcessingToProcessComplete','PJProcessCompleteToNoState']
    for j in ('PJ1','PJ2'): ck('  %s 상태 변화 순서'%j,[e for e,v in ev if e.startswith('PJ') and v['PRJobID']==j]==one)
    ck('  컨트롤 잡 상태 변화 순서',names('CJ')==['CJNoStateToQueued','CJQueuedToSelected','CJSelectedToExecuting','CJExecutingToCompleted','CJCompletedToNoState'],names('CJ'))
    for w,s in (('W1','CAR1.01'),('W5','CAR1.05')): t=[(e[5:],v['SubstLocID']) for e,v in ev if e.startswith('Subst') and not e.startswith('SubstLoc') and v['SubstID']==w and e!='SubstRemoved']; ck('  기판 %s 이동·처리 순서'%w,t==[('NoStateToAtSource',s),('AtSourceToAtWork','ALIGNER'),('AtWorkToAtWork','STAGE'),('NeedsProcessingToInProcess','STAGE'),('InProcessToProcessed','STAGE'),('AtWorkToAtDestination',s)],t)
    ck('캐리어 완료 → 내려 줄 준비 → 가져감 → 다시 올릴 준비',until(lambda:seen('PortTransferBlockedToReadyToLoad',PortID=1)) and [e for e,v in ev if e in('CarrierNotAccessedToInAccess','CarrierInAccessToCarrierComplete','PortTransferBlockedToReadyToUnload','MaterialRemoved','PortTransferBlockedToReadyToLoad') and v['PortID']==1]==['CarrierNotAccessedToInAccess','CarrierInAccessToCarrierComplete','PortTransferBlockedToReadyToUnload','MaterialRemoved','PortTransferBlockedToReadyToLoad'])
    # ---- 2) 예약 없이 온 캐리어, 수동 시작, 멈춤·재개·정지 ---- 25장을 가득 채운다. 느린 PC에서는 이벤트가 1초쯤 늦게 보여서, 장수가 적으면 서버가 정지를 보내기 전에 예제가 다 끝내 버린다
    full='3'*25; n0=len(ev); say('LOAD 2 CAR2 '+full); ck('예약 없이 온 캐리어는 서버 확인 대기',until(lambda:seen('CarrierNoStateToIDWaitingForHost',n0,CarrierID='CAR2',PortID=2)))
    go=L(N4(1),A('ProceedWithCarrier'),A('CAR2'),N1(2),L()); ck('  번호 확인',raw(3,17,go)==('S3F18',[0,[]]) and until(lambda:seen('CarrierSlotMapNotReadToSlotMapWaitingForHost',n0))); i=seen('CarrierSlotMapNotReadToSlotMapWaitingForHost',n0); ck('  읽은 슬롯 상태가 서버에 옴',i and ev[i[0]][1]['SlotMap']==[3]*25,i and ev[i[0]][1]['SlotMap']); ck('  슬롯 확인',raw(3,17,go)==('S3F18',[0,[]]) and until(lambda:seen('CarrierSlotMapWaitingForHostToSlotMapVerificationOK',n0)))
    r=raw(3,29,L(A('LP2'),A('CAR2'),A('S01'),N4(8))); ck('S3F29 꼬리표 읽기 → 예제가 읽은 값',r==('S3F30',['TAG-CAR2',[0,[]]]),r)
    r=raw(16,11,L(N4(1),A('PJ3'),BI(13),L(L(A('CAR2'),L())),L(N1(1),A('RCP_A'),L()),BO(False),L())); ck('S16F11 잡 하나(칸을 비우면 전부, 수동 시작)',r[1][0]=='PJ3' and r[1][1][0]==True,r); raw(14,9,cj('CJ2',['PJ3'])); ck('  준비 뒤 시작 대기',until(lambda:seen('PJSettingUpToWaitingForStart',n0)))
    cmd=lambda c:raw(16,5,L(N4(1),A('PJ3'),A(c),L()))[1][1][0]==True; ck('  시작(START)',cmd('START') and until(lambda:len(seen('SubstInProcessToProcessed',n0))>=2)); ck('  멈춤(PAUSE) → 하던 기판을 끝내고 멈춤',cmd('PAUSE') and until(lambda:seen('PJPausingToPaused',n0))); time.sleep(.3); k=len(ev); time.sleep(.4); ck('  멈춘 동안 움직이지 않음',len(ev)==k,ev[k:k+2])
    r=raw(16,19); ck('  S16F19 잡 목록에 멈춤으로 나옴',r==('S16F20',[['PJ3',7]]),r); r=raw(14,19,L(N4(1),U2(1).encode(),A('Substrate'),A('UpdateSubstrateObject'),L(L(A('SubstID'),A('CAR2.10')),L(A('LotID'),A('LOT9'))))); ck('  S14F19 기판 정보 고치기 → 예제가 수락',r==('S14F20',[0,0,[],[0,[]]]) and raw(14,1,L(A(''),A('Substrate'),L(A('CAR2.10')),L(),L(A('LotID'))))[1][0]==[['CAR2.10',[['LotID','LOT9']]]],r); ck('  재개(RESUME)',cmd('RESUME') and until(lambda:len(seen('SubstInProcessToProcessed',k))>=1)); ck('  정지(STOP) → 잡과 컨트롤 잡이 끝남',cmd('STOP') and until(lambda:seen('CJCompletedToNoState',n0,CtrlJobID='CJ2'))); ck('  프로세스 잡 상태 변화 순서',names('PJ',n0)==['PJNoStateToQueued','PJQueuedToSettingUp','PJSettingUpToWaitingForStart','PJWaitingForStartToProcessing','PJExecutingToPausing','PJPausingToPaused','PJPauseToExecuting','PJExecutingToStopping','PJStoppingToNoState'],names('PJ',n0))
    ck('  다 쓰지 못한 캐리어로 끝남',until(lambda:seen('CarrierInAccessToCarrierStopped',n0,CarrierID='CAR2')) and until(lambda:seen('PortTransferBlockedToReadyToLoad',n0,PortID=2)))
    # ---- 3) 개체 조회, 거절, 형식 오류 ----
    say('LOAD 1 CAR3 311'); until(lambda:seen('CarrierNoStateToIDWaitingForHost',0,CarrierID='CAR3')); q=lambda typ,ids_,flt,at:F(14,1)({'OBJSPEC':'','OBJTYPE':typ,'OBJID':ids_,'FILTER':flt,'ATTRID':at}); m=h.send_and_waitfor_response(q('Carrier',[],[{'ATTRID':'CarrierIDStatus','ATTRDATA':U1(1),'ATTRRELN':0}],['CarrierIDStatus','LocationID','SlotMapStatus'])); r=dec(m.data); ck('S14F1 조건 검색(번호 확인을 기다리는 캐리어)',r==[[['CAR3',[['CarrierIDStatus',1],['LocationID','LP1'],['SlotMapStatus',0]]]],[0,[]]],r)
    r=raw(3,17,L(N4(1),A('CancelCarrier'),A('CAR3'),N1(1),L())); ck('서버가 취소하면 예제가 내려놓음',r[1][0]==0 and until(lambda:seen('CarrierIDWaitingForHostToIDVerificationFailed',0,CarrierID='CAR3')) and until(lambda:seen('CarrierDeleted',0,CarrierID='CAR3')),r)
    r=raw(16,27,L(A('NOPE'),N1(1),L())); ck('없는 컨트롤 잡은 거절',r[0]=='S16F28' and r[1][0]==False and r[1][1][0]==3,r); bad=[]; h.register_stream_function(9,7,lambda hd,m:bad.append(1)); h.protocol.send_stream_function(Raw(16,15,L(N4(1),L(L())))); ck('형식이 틀리면 S9F7',until(lambda:bad))
    # ---- 4) 나머지 기본 기능 ----
    if not dll: s=socket.create_connection(('127.0.0.1',api),5); s.settimeout(10); fl=s.makefile('rw',encoding='utf8',newline='\n')
    def do(**k):
        fl.write(json.dumps(dict(k,id=1))+'\n'); fl.flush()
        while True:
            d=json.loads(fl.readline())
            if 'evt' not in d: return d
    r=raw(2,45,L(N4(1),L(L(N4(100),L(L(BI(1),L(F4(80).encode(),F4(20).encode()))))))); ck('S2F45 한계값 정하기',r[1][0]==0 if isinstance(r[1][0],int) else r[1][0]==b'\0',r); r=raw(2,47,L(N4(100))); ck('S2F47 한계값 조회',r[1][0][0]==100 and [round(x) if isinstance(x,float) else x for x in r[1][0][1][3][0][1:]]==[80,20],r);
    if not dll: k=len(ev); do(cmd='set',values={'100':85.5}); do(cmd='set',values={'100':50}); do(cmd='set',values={'100':10}); do(cmd='set',values={'100':50}); ck('  위·아래로 넘을 때만 이벤트(85.5 → 50 → 10 → 50에서 2건)',until(lambda:len(seen('TemperatureLimit',k))==2) and not until(lambda:len(seen('TemperatureLimit',k))>2,.5),names('Temp',k))
    r=raw(7,23,L(A('FMT1'),A('MODEL'),A('1.0'),L(L(U2(1).encode(),L(A('SPEED'),N4(100))),L(U2(2).encode(),L())))); ck('S7F23 항목형 레시피 → 검사 결과가 S7F27로 옴',r[0]=='S7F24' and until(lambda:verified) and verified[0]==['FMT1',[]],(r,verified)); r=raw(7,25,A('FMT1')); ck('S7F25 되돌려 받기',r[1]==['FMT1','MODEL','1.0',[[1,['SPEED',100]],[2,[]]]],r); ck('S2F25 되돌려 보내기',rq(F(2,25)(b'\x01\x02\xff')) in (b'\x01\x02\xff',[1,2,255]))
    # ---- 5) 운전 중에 GemDriver 가 죽었다 살아남 ----
    say('LOAD 1 CAR4 '+full); until(lambda:seen('CarrierNoStateToIDWaitingForHost',0,CarrierID='CAR4')); go=L(N4(1),A('ProceedWithCarrier'),A('CAR4'),N1(1),L()); raw(3,17,go); until(lambda:seen('CarrierSlotMapNotReadToSlotMapWaitingForHost',0,CarrierID='CAR4')); raw(3,17,go); raw(16,15,L(N4(1),L(pj('PJ4',['CAR4'],[])))); raw(14,9,cj('CJ4',['PJ4'])); ck('운전 시작',until(lambda:seen('SubstInProcessToProcessed',0,SubstID='CAR4.01')))
    if dll: app.kill(); app.wait(); time.sleep(3 if serial else .5); k=len(ev); app=run(); time.sleep(1); ck('운전 중 장비 프로그램 강제 종료 후 재시작',app.poll() is None); until(online,25); say('LOAD 1 CAR4 '+full)
    else: s.close(); dying=time.time(); drv.kill(); drv.wait(); dying=time.time()-dying; time.sleep(3 if serial else .5); k=len(ev); drv=start(); ck('운전 중 GemDriver.exe 강제 종료 후 재시작',until(up))
    def car4():
        try: return dec(h.send_and_waitfor_response(q('Carrier',['CAR4'],[],['CarrierIDStatus','LocationID'])).data)[0]
        except Exception: return None
    ck('  놓여 있는 캐리어를 다시 알림(서버가 S14F1로 확인)' if dll else '  예제가 스스로 다시 붙어 놓여 있는 캐리어를 다시 알림(서버가 S14F1로 확인)',until(lambda:car4()==[['CAR4',[['CarrierIDStatus',1],['LocationID','LP1']]]],25),car4()) # 온라인이 되기 전에 생긴 이벤트는 오지 않으므로 이벤트로는 확인하지 않는다
    raw(3,17,go); until(lambda:seen('CarrierSlotMapNotReadToSlotMapWaitingForHost',k)); raw(3,17,go); until(lambda:len(seen('SubstNoStateToAtSource',k))==25); r=raw(16,15,L(N4(1),L(pj('PJ5',['CAR4'],[9,10])))); raw(14,9,cj('CJ5',['PJ5'])); ck('  서버가 잡을 다시 만들면 끝까지 진행',until(lambda:seen('CJCompletedToNoState',k,CtrlJobID='CJ5'),30) and len(seen('SubstInProcessToProcessed',k))==2 and until(lambda:seen('CarrierInAccessToCarrierComplete',k)),(r,names('CJ',k)))
    dead=('연결되지 않음','연결 끊김','not connected')+(() if dll else ('NO SUBSTRATE AT',)+(('시간 초과','timeout') if dying>2 else ())) # 새로 켜진 드라이버는 그때 나르던 기판을 모른다. PC가 느려 죽는 데 오래 걸리면 그동안은 대답이 없다
    until(lambda:seen('MaterialRemoved',k)); say('QUIT'); ck('예제 정상 종료',until(lambda:app.poll() is not None,60) and app.returncode==0,app.poll()); out.flush(); no=[l for l in open(os.path.join(tmp,'app.txt'),encoding='utf8',errors='replace').read().splitlines() if ('거절' in l or 'refused' in l) and not any(x in l for x in dead)]; ck('예제에서 뜻밖의 거절 없음(드라이버가 죽어 있던 동안 제외)',not no,no[:5]); print('INFO 받은 이벤트 %d건, 종류 %d'%(len(ev),len({e for e,v in ev})))
except Exception as e: import traceback; traceback.print_exc(file=sys.stdout); ck('시험 중단 '+repr(e),False)
finally:
    for p in (app,drv):
        if p and p.poll() is None: p.kill(); p.wait()
    out.close(); shutil.rmtree(tmp,ignore_errors=True)
print('== interop_gem300'+(' dll' if dll else '')+': %d 통과, %d 실패'%(sum(res),len(res)-sum(res)),flush=True); os._exit(0 if all(res) else 1)
