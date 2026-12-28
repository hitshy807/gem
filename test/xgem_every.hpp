// generate.py가 만든다. 직접 고치지 않는다
struct Every : Rows
{
    void OnXGemStateEvent(long state) { Row(*this, "OnXGemStateEvent").i(state); }
    void OnGEMCommStateChanged(long state) { Row(*this, "OnGEMCommStateChanged").i(state); }
    void OnGEMErrorEvent(LPCTSTR function, long code) { Row(*this, "OnGEMErrorEvent").s(function).i(code); }
    void OnGEMControlStateChanged(long state) { Row(*this, "OnGEMControlStateChanged").i(state); }
    void OnGEMReqOffline(long msg, long from, long to) { Row(*this, "OnGEMReqOffline").i(msg).i(from).i(to); }
    void OnGEMReqOnline(long msg, long from, long to) { Row(*this, "OnGEMReqOnline").i(msg).i(from).i(to); }
    void OnGEMSpoolStateChanged(long state, long load, long unload, LPCTSTR fullTime, long maxTransmit, long count, long total, long failed) { Row(*this, "OnGEMSpoolStateChanged").i(state).i(load).i(unload).s(fullTime).i(maxTransmit).i(count).i(total).i(failed); }
    void OnGEMNotifyPerformanceWarning(long level) { Row(*this, "OnGEMNotifyPerformanceWarning").i(level); }
    void OnGEMReqChangeECV(long msg, long count, long FAR* ids, BSTR FAR* values) { Row(*this, "OnGEMReqChangeECV").i(msg).i(count).is(ids, count).ss(values, count); }
    void OnGEMECVChanged(long count, long FAR* ids, BSTR FAR* values) { Row(*this, "OnGEMECVChanged").i(count).is(ids, count).ss(values, count); }
    void OnGEMRspAllECInfo(long count, long FAR* ids, BSTR FAR* names, BSTR FAR* values, BSTR FAR* defaults, BSTR FAR* mins, BSTR FAR* maxs, BSTR FAR* units) { Row(*this, "OnGEMRspAllECInfo").i(count).is(ids, count).ss(names, count).ss(values, count).ss(defaults, count).ss(mins, count).ss(maxs, count).ss(units, count); }
    void OnGEMReqRemoteCommand(long msg, LPCTSTR command, long count, BSTR FAR* names, BSTR FAR* values) { Row(*this, "OnGEMReqRemoteCommand").i(msg).s(command).i(count).ss(names, count).ss(values, count); }
    void OnGEMTerminalMessage(long terminal, LPCTSTR text) { Row(*this, "OnGEMTerminalMessage").i(terminal).s(text); }
    void OnGEMTerminalMultiMessage(long terminal, long count, BSTR FAR* texts) { Row(*this, "OnGEMTerminalMultiMessage").i(terminal).i(count).ss(texts, count); }
    void OnGEMReqGetDateTime(long msg) { Row(*this, "OnGEMReqGetDateTime").i(msg); }
    void OnGEMRspGetDateTime(LPCTSTR time) { Row(*this, "OnGEMRspGetDateTime").s(time); }
    void OnGEMReqDateTime(long msg, LPCTSTR time) { Row(*this, "OnGEMReqDateTime").i(msg).s(time); }
    void OnGEMRspLoopback(long count, long FAR* values) { Row(*this, "OnGEMRspLoopback").i(count).is(values, count); }
    void OnGEMReqPPLoadInquire(long msg, LPCTSTR recipe, long length) { Row(*this, "OnGEMReqPPLoadInquire").i(msg).s(recipe).i(length); }
    void OnGEMRspPPLoadInquire(LPCTSTR recipe, long result) { Row(*this, "OnGEMRspPPLoadInquire").s(recipe).i(result); }
    void OnGEMReqPPSend(long msg, LPCTSTR recipe, long length, BYTE FAR* body) { Row(*this, "OnGEMReqPPSend").i(msg).s(recipe).i(length).b(body, length); }
    void OnGEMRspPPSend(LPCTSTR recipe, long result) { Row(*this, "OnGEMRspPPSend").s(recipe).i(result); }
    void OnGEMReqPP(long msg, LPCTSTR recipe) { Row(*this, "OnGEMReqPP").i(msg).s(recipe); }
    void OnGEMRspPP(LPCTSTR recipe, long length, BYTE FAR* body) { Row(*this, "OnGEMRspPP").s(recipe).i(length).b(body, length); }
    void OnGEMReqPPDelete(long msg, long count, BSTR FAR* recipes) { Row(*this, "OnGEMReqPPDelete").i(msg).i(count).ss(recipes, count); }
    void OnGEMReqPPList(long msg) { Row(*this, "OnGEMReqPPList").i(msg); }
    void OnGEMReqPPFmtSend(long msg, LPCTSTR recipe, LPCTSTR model, LPCTSTR revision, long count, BSTR FAR* codes, long FAR* paramCounts, BSTR FAR* parameters) { Row(*this, "OnGEMReqPPFmtSend").i(msg).s(recipe).s(model).s(revision).i(count).ss(codes, count).is(paramCounts, count).ss(parameters, xgem::total(paramCounts, count)); }
    void OnGEMReqPPFmtSend2(long msg, LPCTSTR recipe, LPCTSTR model, LPCTSTR revision, long count, BSTR FAR* codes, long FAR* paramCounts, BSTR FAR* names, BSTR FAR* values) { Row(*this, "OnGEMReqPPFmtSend2").i(msg).s(recipe).s(model).s(revision).i(count).ss(codes, count).is(paramCounts, count).ss(names, xgem::total(paramCounts, count)).ss(values, xgem::total(paramCounts, count)); }
    void OnGEMRspPPFmtSend(LPCTSTR recipe, long result) { Row(*this, "OnGEMRspPPFmtSend").s(recipe).i(result); }
    void OnGEMReqPPFmt(long msg, LPCTSTR recipe) { Row(*this, "OnGEMReqPPFmt").i(msg).s(recipe); }
    void OnGEMRspPPFmt(LPCTSTR recipe, LPCTSTR model, LPCTSTR revision, long count, BSTR FAR* codes, long FAR* paramCounts, BSTR FAR* parameters) { Row(*this, "OnGEMRspPPFmt").s(recipe).s(model).s(revision).i(count).ss(codes, count).is(paramCounts, count).ss(parameters, xgem::total(paramCounts, count)); }
    void OnGEMRspPPFmt2(LPCTSTR recipe, LPCTSTR model, LPCTSTR revision, long count, BSTR FAR* codes, long FAR* paramCounts, BSTR FAR* names, BSTR FAR* values) { Row(*this, "OnGEMRspPPFmt2").s(recipe).s(model).s(revision).i(count).ss(codes, count).is(paramCounts, count).ss(names, xgem::total(paramCounts, count)).ss(values, xgem::total(paramCounts, count)); }
    void OnGEMRspPPFmtVerification(LPCTSTR recipe, long result) { Row(*this, "OnGEMRspPPFmtVerification").s(recipe).i(result); }
    void OnGEMReqPPSendEx(long msg, LPCTSTR recipe, LPCTSTR path) { Row(*this, "OnGEMReqPPSendEx").i(msg).s(recipe).s(path); }
    void OnGEMRspPPSendEx(LPCTSTR recipe, LPCTSTR path, long result) { Row(*this, "OnGEMRspPPSendEx").s(recipe).s(path).i(result); }
    void OnGEMReqPPEx(long msg, LPCTSTR recipe, LPCTSTR path) { Row(*this, "OnGEMReqPPEx").i(msg).s(recipe).s(path); }
    void OnGEMRspPPEx(LPCTSTR recipe, LPCTSTR path) { Row(*this, "OnGEMRspPPEx").s(recipe).s(path); }
    void OnSECSMessageReceived(long obj, long stream, long function, long sys) { Row(*this, "OnSECSMessageReceived").i(obj).i(stream).i(function).i(sys); }
    void OnGEMSecondaryMsgReceived(long stream, long function, long sys, LPCTSTR first, LPCTSTR second, LPCTSTR third) { Row(*this, "OnGEMSecondaryMsgReceived").i(stream).i(function).i(sys).s(first).s(second).s(third); }
    void OnCMSTransferStateChanged(LPCTSTR loc, long state) { Row(*this, "OnCMSTransferStateChanged").s(loc).i(state); }
    void OnCMSAccessModeStateChanged(LPCTSTR loc, long state) { Row(*this, "OnCMSAccessModeStateChanged").s(loc).i(state); }
    void OnCMSReservationStateChanged(LPCTSTR loc, long state) { Row(*this, "OnCMSReservationStateChanged").s(loc).i(state); }
    void OnCMSAssociationStateChanged(LPCTSTR loc, long state) { Row(*this, "OnCMSAssociationStateChanged").s(loc).i(state); }
    void OnCMSCarrierIDStatusChanged(LPCTSTR loc, long state, LPCTSTR carrier) { Row(*this, "OnCMSCarrierIDStatusChanged").s(loc).i(state).s(carrier); }
    void OnCMSSlotMapStatusChanged(LPCTSTR loc, long state, LPCTSTR carrier) { Row(*this, "OnCMSSlotMapStatusChanged").s(loc).i(state).s(carrier); }
    void OnCMSCarrierAccessStatusChanged(LPCTSTR loc, long state, LPCTSTR carrier) { Row(*this, "OnCMSCarrierAccessStatusChanged").s(loc).i(state).s(carrier); }
    void OnCMSCarrierVerifySucceeded(long type, LPCTSTR loc, LPCTSTR carrier, LPCTSTR map, long count, BSTR FAR* lots, BSTR FAR* substrates, LPCTSTR usage) { Row(*this, "OnCMSCarrierVerifySucceeded").i(type).s(loc).s(carrier).s(map).i(count).ss(lots, count).ss(substrates, count).s(usage); }
    void OnCMSCarrierVerifyFailed(long type, LPCTSTR loc, LPCTSTR carrier, long reason) { Row(*this, "OnCMSCarrierVerifyFailed").i(type).s(loc).s(carrier).i(reason); }
    void OnCMSCarrierIDVerifyDisplay(LPCTSTR loc, LPCTSTR carrier, long type, long result) { Row(*this, "OnCMSCarrierIDVerifyDisplay").s(loc).s(carrier).i(type).i(result); }
    void OnCMSSlotMapVerifyDisplay(LPCTSTR loc, LPCTSTR carrier, long type, LPCTSTR map, LPCTSTR readMap, long result) { Row(*this, "OnCMSSlotMapVerifyDisplay").s(loc).s(carrier).i(type).s(map).s(readMap).i(result); }
    void OnCMSCarrierDeleted(LPCTSTR carrier) { Row(*this, "OnCMSCarrierDeleted").s(carrier); }
    void OnCMSCarrierReCreated(LPCTSTR loc, LPCTSTR carrier) { Row(*this, "OnCMSCarrierReCreated").s(loc).s(carrier); }
    void OnCMSCarrierInStart(LPCTSTR loc, LPCTSTR carrier) { Row(*this, "OnCMSCarrierInStart").s(loc).s(carrier); }
    void OnCMSSubstrateCountChanged(LPCTSTR carrier, long count) { Row(*this, "OnCMSSubstrateCountChanged").s(carrier).i(count); }
    void OnCMSUsageChanged(LPCTSTR carrier, LPCTSTR usage) { Row(*this, "OnCMSUsageChanged").s(carrier).s(usage); }
    void OnCMSCancelAllCarrierOut() { Row(*this, "OnCMSCancelAllCarrierOut"); }
    void OnCMSServiceReceived(long service, LPCTSTR loc, LPCTSTR carrier, LPCTSTR map, long count, BSTR FAR* lots, BSTR FAR* substrates, LPCTSTR usage) { Row(*this, "OnCMSServiceReceived").i(service).s(loc).s(carrier).s(map).i(count).ss(lots, count).ss(substrates, count).s(usage); }
    void OnCMSReqCancelCarrier(long msg, LPCTSTR loc, LPCTSTR carrier) { Row(*this, "OnCMSReqCancelCarrier").i(msg).s(loc).s(carrier); }
    void OnCMSReqCancelCarrierAtPort(long msg, LPCTSTR loc) { Row(*this, "OnCMSReqCancelCarrierAtPort").i(msg).s(loc); }
    void OnCMSReqCancelCarrierOut(long msg, LPCTSTR carrier) { Row(*this, "OnCMSReqCancelCarrierOut").i(msg).s(carrier); }
    void OnCMSReqCarrierIn(long msg, LPCTSTR loc, LPCTSTR carrier) { Row(*this, "OnCMSReqCarrierIn").i(msg).s(loc).s(carrier); }
    void OnCMSReqCarrierOut(long msg, LPCTSTR loc, LPCTSTR carrier) { Row(*this, "OnCMSReqCarrierOut").i(msg).s(loc).s(carrier); }
    void OnCMSReqCarrierRelease(long msg, LPCTSTR loc, LPCTSTR carrier) { Row(*this, "OnCMSReqCarrierRelease").i(msg).s(loc).s(carrier); }
    void OnCMSReqChangeAccess(long msg, long mode, long count, BSTR FAR* locs) { Row(*this, "OnCMSReqChangeAccess").i(msg).i(mode).i(count).ss(locs, count); }
    void OnCMSReqChangeServiceStatus(long msg, LPCTSTR loc, long state) { Row(*this, "OnCMSReqChangeServiceStatus").i(msg).s(loc).i(state); }
    void OnCMSReqCarrierTagReadData(long msg, LPCTSTR loc, LPCTSTR carrier, LPCTSTR segment, long length) { Row(*this, "OnCMSReqCarrierTagReadData").i(msg).s(loc).s(carrier).s(segment).i(length); }
    void OnCMSReqCarrierTagWriteData(long msg, LPCTSTR loc, LPCTSTR carrier, LPCTSTR segment, long length, LPCTSTR data) { Row(*this, "OnCMSReqCarrierTagWriteData").i(msg).s(loc).s(carrier).s(segment).i(length).s(data); }
    void OnCMSRspBind(LPCTSTR loc, LPCTSTR carrier, long result) { Row(*this, "OnCMSRspBind").s(loc).s(carrier).i(result); }
    void OnCMSRspCancelBind(LPCTSTR loc, LPCTSTR carrier, long result) { Row(*this, "OnCMSRspCancelBind").s(loc).s(carrier).i(result); }
    void OnCMSRspProceedCarrier(LPCTSTR loc, LPCTSTR carrier, long count, BSTR FAR* lots, BSTR FAR* substrates, LPCTSTR usage, long result) { Row(*this, "OnCMSRspProceedCarrier").s(loc).s(carrier).i(count).ss(lots, count).ss(substrates, count).s(usage).i(result); }
    void OnCMSRspCancelCarrier(LPCTSTR loc, LPCTSTR carrier, long result) { Row(*this, "OnCMSRspCancelCarrier").s(loc).s(carrier).i(result); }
    void OnCMSRspCarrierIn(LPCTSTR loc, LPCTSTR carrier, long result) { Row(*this, "OnCMSRspCarrierIn").s(loc).s(carrier).i(result); }
    void OnCMSRspCarrierReCreate(LPCTSTR loc, LPCTSTR carrier, long result) { Row(*this, "OnCMSRspCarrierReCreate").s(loc).s(carrier).i(result); }
    void OnCMSRspChangeServiceStatus(LPCTSTR loc, long state, long result) { Row(*this, "OnCMSRspChangeServiceStatus").s(loc).i(state).i(result); }
    void OnCMSRspChangeAccess(long mode, LPCTSTR loc, long result) { Row(*this, "OnCMSRspChangeAccess").i(mode).s(loc).i(result); }
    void OnPJReqVerify(long msg, long count, BSTR FAR* jobs, long FAR* formats, long FAR* autos, long FAR* orders, long FAR* materialCounts, BSTR FAR* materials, BSTR FAR* slots, long FAR* methods, BSTR FAR* recipes, long FAR* paramCounts, BSTR FAR* names, BSTR FAR* values) { Row(*this, "OnPJReqVerify").i(msg).i(count).ss(jobs, count).is(formats, count).is(autos, count).is(orders, count).is(materialCounts, count).ss(materials, xgem::total(materialCounts, count)).ss(slots, xgem::total(materialCounts, count)).is(methods, count).ss(recipes, count).is(paramCounts, count).ss(names, xgem::total(paramCounts, count)).ss(values, xgem::total(paramCounts, count)); }
    void OnPJCreated(LPCTSTR job, long format, long autoStart, long order, long count, BSTR FAR* materials, BSTR FAR* slots, long method, LPCTSTR recipe, long paramCount, BSTR FAR* names, BSTR FAR* values) { Row(*this, "OnPJCreated").s(job).i(format).i(autoStart).i(order).i(count).ss(materials, count).ss(slots, count).i(method).s(recipe).i(paramCount).ss(names, paramCount).ss(values, paramCount); }
    void OnPJStateChanged(LPCTSTR job, long state) { Row(*this, "OnPJStateChanged").s(job).i(state); }
    void OnPJSettingUpStart(LPCTSTR job) { Row(*this, "OnPJSettingUpStart").s(job); }
    void OnPJManualStartDisplay(LPCTSTR job) { Row(*this, "OnPJManualStartDisplay").s(job); }
    void OnPJDeleted(LPCTSTR job) { Row(*this, "OnPJDeleted").s(job); }
    void OnPJReqCommand(long msg, LPCTSTR job, long command) { Row(*this, "OnPJReqCommand").i(msg).s(job).i(command); }
    void OnPJReqSetRecipeVariable(long msg, LPCTSTR job, long paramCount, BSTR FAR* names, BSTR FAR* values) { Row(*this, "OnPJReqSetRecipeVariable").i(msg).s(job).i(paramCount).ss(names, paramCount).ss(values, paramCount); }
    void OnPJReqSetStartMethod(long msg, long count, BSTR FAR* jobs, long autoStart) { Row(*this, "OnPJReqSetStartMethod").i(msg).i(count).ss(jobs, count).i(autoStart); }
    void OnPJReqSetMtrlOrder(long msg, long order) { Row(*this, "OnPJReqSetMtrlOrder").i(msg).i(order); }
    void OnPJRspCreate(LPCTSTR job, long result) { Row(*this, "OnPJRspCreate").s(job).i(result); }
    void OnPJRspCommand(LPCTSTR job, long command, long result) { Row(*this, "OnPJRspCommand").s(job).i(command).i(result); }
    void OnPJRspGetJob(LPCTSTR job, long format, long autoStart, long order, long count, BSTR FAR* materials, BSTR FAR* slots, long method, LPCTSTR recipe, long paramCount, BSTR FAR* names, BSTR FAR* values) { Row(*this, "OnPJRspGetJob").s(job).i(format).i(autoStart).i(order).i(count).ss(materials, count).ss(slots, count).i(method).s(recipe).i(paramCount).ss(names, paramCount).ss(values, paramCount); }
    void OnPJRspGetAllJobID(long count, BSTR FAR* jobs) { Row(*this, "OnPJRspGetAllJobID").i(count).ss(jobs, count); }
    void OnCJCreated(LPCTSTR job, long autoStart, long count, BSTR FAR* processJobs) { Row(*this, "OnCJCreated").s(job).i(autoStart).i(count).ss(processJobs, count); }
    void OnCJStateChanged(LPCTSTR job, long state) { Row(*this, "OnCJStateChanged").s(job).i(state); }
    void OnCJManualStartDisplay(LPCTSTR job) { Row(*this, "OnCJManualStartDisplay").s(job); }
    void OnCJDeleted(LPCTSTR job) { Row(*this, "OnCJDeleted").s(job); }
    void OnCJHOQJobChanged(LPCTSTR job) { Row(*this, "OnCJHOQJobChanged").s(job); }
    void OnCJReqVerify(long msg, LPCTSTR job, long carriers, BSTR FAR* carrierIds, long count, BSTR FAR* processJobs, long order, long autoStart) { Row(*this, "OnCJReqVerify").i(msg).s(job).i(carriers).ss(carrierIds, carriers).i(count).ss(processJobs, count).i(order).i(autoStart); }
    void OnCJReqCommand(long msg, LPCTSTR job, long command) { Row(*this, "OnCJReqCommand").i(msg).s(job).i(command); }
    void OnCJRspCreate(LPCTSTR job, long result) { Row(*this, "OnCJRspCreate").s(job).i(result); }
    void OnCJRspCommand(LPCTSTR job, long command, long result) { Row(*this, "OnCJRspCommand").s(job).i(command).i(result); }
    void OnCJRspSelect(LPCTSTR job, long result) { Row(*this, "OnCJRspSelect").s(job).i(result); }
    void OnCJRspHOQJob(LPCTSTR job, long result) { Row(*this, "OnCJRspHOQJob").s(job).i(result); }
    void OnCJGetHOQJob(LPCTSTR job) { Row(*this, "OnCJGetHOQJob").s(job); }
    void OnCJRspGetJob(LPCTSTR job, long autoStart, long count, BSTR FAR* processJobs, long result) { Row(*this, "OnCJRspGetJob").s(job).i(autoStart).i(count).ss(processJobs, count).i(result); }
    void OnCJRspGetAllJobID(long count, BSTR FAR* jobs) { Row(*this, "OnCJRspGetAllJobID").i(count).ss(jobs, count); }
    void OnSTSSubstLocStateChanged(LPCTSTR loc, long state) { Row(*this, "OnSTSSubstLocStateChanged").s(loc).i(state); }
    void OnSTSBatchLocStateChanged(LPCTSTR loc, long state) { Row(*this, "OnSTSBatchLocStateChanged").s(loc).i(state); }
    void OnSTSTransportChanged(LPCTSTR loc, LPCTSTR substrate, long state) { Row(*this, "OnSTSTransportChanged").s(loc).s(substrate).i(state); }
    void OnSTSProcessingChanged(LPCTSTR loc, LPCTSTR substrate, long state) { Row(*this, "OnSTSProcessingChanged").s(loc).s(substrate).i(state); }
    void OnSTSReadingChanged(LPCTSTR loc, LPCTSTR substrate, long state) { Row(*this, "OnSTSReadingChanged").s(loc).s(substrate).i(state); }
    void OnSTSSubstrateCreated(LPCTSTR loc, LPCTSTR substrate, long type, long transport, long processing) { Row(*this, "OnSTSSubstrateCreated").s(loc).s(substrate).i(type).i(transport).i(processing); }
    void OnSTSSubstrateDeleted(LPCTSTR substrate) { Row(*this, "OnSTSSubstrateDeleted").s(substrate); }
    void OnSTSConfirmSucceeded(LPCTSTR loc, LPCTSTR substrate, LPCTSTR read) { Row(*this, "OnSTSConfirmSucceeded").s(loc).s(substrate).s(read); }
    void OnSTSConfirmFailed(LPCTSTR loc, LPCTSTR substrate) { Row(*this, "OnSTSConfirmFailed").s(loc).s(substrate); }
    void OnSTSConfirmDisplay(LPCTSTR loc, LPCTSTR substrate, LPCTSTR read) { Row(*this, "OnSTSConfirmDisplay").s(loc).s(substrate).s(read); }
    void OnSTSReqCreateSubstrate(long msg, LPCTSTR loc, LPCTSTR substrate) { Row(*this, "OnSTSReqCreateSubstrate").i(msg).s(loc).s(substrate); }
    void OnSTSReqCancelSubstrate(long msg, LPCTSTR loc, LPCTSTR substrate) { Row(*this, "OnSTSReqCancelSubstrate").i(msg).s(loc).s(substrate); }
    void OnSTSReqUpdateSubstrate(long msg, LPCTSTR loc, LPCTSTR substrate, long type, long transport, long processing) { Row(*this, "OnSTSReqUpdateSubstrate").i(msg).s(loc).s(substrate).i(type).i(transport).i(processing); }
    void OnSTSReqDeleteSubstrate(long msg, LPCTSTR loc, LPCTSTR substrate) { Row(*this, "OnSTSReqDeleteSubstrate").i(msg).s(loc).s(substrate); }
    void OnSTSRspCreateSubstrate(LPCTSTR loc, LPCTSTR substrate, long result) { Row(*this, "OnSTSRspCreateSubstrate").s(loc).s(substrate).i(result); }
    void OnSTSRspCancelSubstrate(LPCTSTR loc, LPCTSTR substrate, long result) { Row(*this, "OnSTSRspCancelSubstrate").s(loc).s(substrate).i(result); }
    void OnSTSRspDeleteSubstrate(LPCTSTR loc, LPCTSTR substrate, long result) { Row(*this, "OnSTSRspDeleteSubstrate").s(loc).s(substrate).i(result); }
    void members(CXGem& g)
    {
        g.OnXGemStateEvent(this, &Every::OnXGemStateEvent);
        g.OnGEMCommStateChanged(this, &Every::OnGEMCommStateChanged);
        g.OnGEMErrorEvent(this, &Every::OnGEMErrorEvent);
        g.OnGEMControlStateChanged(this, &Every::OnGEMControlStateChanged);
        g.OnGEMReqOffline(this, &Every::OnGEMReqOffline);
        g.OnGEMReqOnline(this, &Every::OnGEMReqOnline);
        g.OnGEMSpoolStateChanged(this, &Every::OnGEMSpoolStateChanged);
        g.OnGEMNotifyPerformanceWarning(this, &Every::OnGEMNotifyPerformanceWarning);
        g.OnGEMReqChangeECV(this, &Every::OnGEMReqChangeECV);
        g.OnGEMECVChanged(this, &Every::OnGEMECVChanged);
        g.OnGEMRspAllECInfo(this, &Every::OnGEMRspAllECInfo);
        g.OnGEMReqRemoteCommand(this, &Every::OnGEMReqRemoteCommand);
        g.OnGEMTerminalMessage(this, &Every::OnGEMTerminalMessage);
        g.OnGEMTerminalMultiMessage(this, &Every::OnGEMTerminalMultiMessage);
        g.OnGEMReqGetDateTime(this, &Every::OnGEMReqGetDateTime);
        g.OnGEMRspGetDateTime(this, &Every::OnGEMRspGetDateTime);
        g.OnGEMReqDateTime(this, &Every::OnGEMReqDateTime);
        g.OnGEMRspLoopback(this, &Every::OnGEMRspLoopback);
        g.OnGEMReqPPLoadInquire(this, &Every::OnGEMReqPPLoadInquire);
        g.OnGEMRspPPLoadInquire(this, &Every::OnGEMRspPPLoadInquire);
        g.OnGEMReqPPSend(this, &Every::OnGEMReqPPSend);
        g.OnGEMRspPPSend(this, &Every::OnGEMRspPPSend);
        g.OnGEMReqPP(this, &Every::OnGEMReqPP);
        g.OnGEMRspPP(this, &Every::OnGEMRspPP);
        g.OnGEMReqPPDelete(this, &Every::OnGEMReqPPDelete);
        g.OnGEMReqPPList(this, &Every::OnGEMReqPPList);
        g.OnGEMReqPPFmtSend(this, &Every::OnGEMReqPPFmtSend);
        g.OnGEMReqPPFmtSend2(this, &Every::OnGEMReqPPFmtSend2);
        g.OnGEMRspPPFmtSend(this, &Every::OnGEMRspPPFmtSend);
        g.OnGEMReqPPFmt(this, &Every::OnGEMReqPPFmt);
        g.OnGEMRspPPFmt(this, &Every::OnGEMRspPPFmt);
        g.OnGEMRspPPFmt2(this, &Every::OnGEMRspPPFmt2);
        g.OnGEMRspPPFmtVerification(this, &Every::OnGEMRspPPFmtVerification);
        g.OnGEMReqPPSendEx(this, &Every::OnGEMReqPPSendEx);
        g.OnGEMRspPPSendEx(this, &Every::OnGEMRspPPSendEx);
        g.OnGEMReqPPEx(this, &Every::OnGEMReqPPEx);
        g.OnGEMRspPPEx(this, &Every::OnGEMRspPPEx);
        g.OnSECSMessageReceived(this, &Every::OnSECSMessageReceived);
        g.OnGEMSecondaryMsgReceived(this, &Every::OnGEMSecondaryMsgReceived);
        g.OnCMSTransferStateChanged(this, &Every::OnCMSTransferStateChanged);
        g.OnCMSAccessModeStateChanged(this, &Every::OnCMSAccessModeStateChanged);
        g.OnCMSReservationStateChanged(this, &Every::OnCMSReservationStateChanged);
        g.OnCMSAssociationStateChanged(this, &Every::OnCMSAssociationStateChanged);
        g.OnCMSCarrierIDStatusChanged(this, &Every::OnCMSCarrierIDStatusChanged);
        g.OnCMSSlotMapStatusChanged(this, &Every::OnCMSSlotMapStatusChanged);
        g.OnCMSCarrierAccessStatusChanged(this, &Every::OnCMSCarrierAccessStatusChanged);
        g.OnCMSCarrierVerifySucceeded(this, &Every::OnCMSCarrierVerifySucceeded);
        g.OnCMSCarrierVerifyFailed(this, &Every::OnCMSCarrierVerifyFailed);
        g.OnCMSCarrierIDVerifyDisplay(this, &Every::OnCMSCarrierIDVerifyDisplay);
        g.OnCMSSlotMapVerifyDisplay(this, &Every::OnCMSSlotMapVerifyDisplay);
        g.OnCMSCarrierDeleted(this, &Every::OnCMSCarrierDeleted);
        g.OnCMSCarrierReCreated(this, &Every::OnCMSCarrierReCreated);
        g.OnCMSCarrierInStart(this, &Every::OnCMSCarrierInStart);
        g.OnCMSSubstrateCountChanged(this, &Every::OnCMSSubstrateCountChanged);
        g.OnCMSUsageChanged(this, &Every::OnCMSUsageChanged);
        g.OnCMSCancelAllCarrierOut(this, &Every::OnCMSCancelAllCarrierOut);
        g.OnCMSServiceReceived(this, &Every::OnCMSServiceReceived);
        g.OnCMSReqCancelCarrier(this, &Every::OnCMSReqCancelCarrier);
        g.OnCMSReqCancelCarrierAtPort(this, &Every::OnCMSReqCancelCarrierAtPort);
        g.OnCMSReqCancelCarrierOut(this, &Every::OnCMSReqCancelCarrierOut);
        g.OnCMSReqCarrierIn(this, &Every::OnCMSReqCarrierIn);
        g.OnCMSReqCarrierOut(this, &Every::OnCMSReqCarrierOut);
        g.OnCMSReqCarrierRelease(this, &Every::OnCMSReqCarrierRelease);
        g.OnCMSReqChangeAccess(this, &Every::OnCMSReqChangeAccess);
        g.OnCMSReqChangeServiceStatus(this, &Every::OnCMSReqChangeServiceStatus);
        g.OnCMSReqCarrierTagReadData(this, &Every::OnCMSReqCarrierTagReadData);
        g.OnCMSReqCarrierTagWriteData(this, &Every::OnCMSReqCarrierTagWriteData);
        g.OnCMSRspBind(this, &Every::OnCMSRspBind);
        g.OnCMSRspCancelBind(this, &Every::OnCMSRspCancelBind);
        g.OnCMSRspProceedCarrier(this, &Every::OnCMSRspProceedCarrier);
        g.OnCMSRspCancelCarrier(this, &Every::OnCMSRspCancelCarrier);
        g.OnCMSRspCarrierIn(this, &Every::OnCMSRspCarrierIn);
        g.OnCMSRspCarrierReCreate(this, &Every::OnCMSRspCarrierReCreate);
        g.OnCMSRspChangeServiceStatus(this, &Every::OnCMSRspChangeServiceStatus);
        g.OnCMSRspChangeAccess(this, &Every::OnCMSRspChangeAccess);
        g.OnPJReqVerify(this, &Every::OnPJReqVerify);
        g.OnPJCreated(this, &Every::OnPJCreated);
        g.OnPJStateChanged(this, &Every::OnPJStateChanged);
        g.OnPJSettingUpStart(this, &Every::OnPJSettingUpStart);
        g.OnPJManualStartDisplay(this, &Every::OnPJManualStartDisplay);
        g.OnPJDeleted(this, &Every::OnPJDeleted);
        g.OnPJReqCommand(this, &Every::OnPJReqCommand);
        g.OnPJReqSetRecipeVariable(this, &Every::OnPJReqSetRecipeVariable);
        g.OnPJReqSetStartMethod(this, &Every::OnPJReqSetStartMethod);
        g.OnPJReqSetMtrlOrder(this, &Every::OnPJReqSetMtrlOrder);
        g.OnPJRspCreate(this, &Every::OnPJRspCreate);
        g.OnPJRspCommand(this, &Every::OnPJRspCommand);
        g.OnPJRspGetJob(this, &Every::OnPJRspGetJob);
        g.OnPJRspGetAllJobID(this, &Every::OnPJRspGetAllJobID);
        g.OnCJCreated(this, &Every::OnCJCreated);
        g.OnCJStateChanged(this, &Every::OnCJStateChanged);
        g.OnCJManualStartDisplay(this, &Every::OnCJManualStartDisplay);
        g.OnCJDeleted(this, &Every::OnCJDeleted);
        g.OnCJHOQJobChanged(this, &Every::OnCJHOQJobChanged);
        g.OnCJReqVerify(this, &Every::OnCJReqVerify);
        g.OnCJReqCommand(this, &Every::OnCJReqCommand);
        g.OnCJRspCreate(this, &Every::OnCJRspCreate);
        g.OnCJRspCommand(this, &Every::OnCJRspCommand);
        g.OnCJRspSelect(this, &Every::OnCJRspSelect);
        g.OnCJRspHOQJob(this, &Every::OnCJRspHOQJob);
        g.OnCJGetHOQJob(this, &Every::OnCJGetHOQJob);
        g.OnCJRspGetJob(this, &Every::OnCJRspGetJob);
        g.OnCJRspGetAllJobID(this, &Every::OnCJRspGetAllJobID);
        g.OnSTSSubstLocStateChanged(this, &Every::OnSTSSubstLocStateChanged);
        g.OnSTSBatchLocStateChanged(this, &Every::OnSTSBatchLocStateChanged);
        g.OnSTSTransportChanged(this, &Every::OnSTSTransportChanged);
        g.OnSTSProcessingChanged(this, &Every::OnSTSProcessingChanged);
        g.OnSTSReadingChanged(this, &Every::OnSTSReadingChanged);
        g.OnSTSSubstrateCreated(this, &Every::OnSTSSubstrateCreated);
        g.OnSTSSubstrateDeleted(this, &Every::OnSTSSubstrateDeleted);
        g.OnSTSConfirmSucceeded(this, &Every::OnSTSConfirmSucceeded);
        g.OnSTSConfirmFailed(this, &Every::OnSTSConfirmFailed);
        g.OnSTSConfirmDisplay(this, &Every::OnSTSConfirmDisplay);
        g.OnSTSReqCreateSubstrate(this, &Every::OnSTSReqCreateSubstrate);
        g.OnSTSReqCancelSubstrate(this, &Every::OnSTSReqCancelSubstrate);
        g.OnSTSReqUpdateSubstrate(this, &Every::OnSTSReqUpdateSubstrate);
        g.OnSTSReqDeleteSubstrate(this, &Every::OnSTSReqDeleteSubstrate);
        g.OnSTSRspCreateSubstrate(this, &Every::OnSTSRspCreateSubstrate);
        g.OnSTSRspCancelSubstrate(this, &Every::OnSTSRspCancelSubstrate);
        g.OnSTSRspDeleteSubstrate(this, &Every::OnSTSRspDeleteSubstrate);
    }
    void lambdas(CXGem& g)
    {
        g.OnXGemStateEvent([this](long state) { Row(*this, "OnXGemStateEvent").i(state); });
        g.OnGEMCommStateChanged([this](long state) { Row(*this, "OnGEMCommStateChanged").i(state); });
        g.OnGEMErrorEvent([this](const std::string& function, long code) { Row(*this, "OnGEMErrorEvent").s(function).i(code); });
        g.OnGEMControlStateChanged([this](long state) { Row(*this, "OnGEMControlStateChanged").i(state); });
        g.OnGEMReqOffline([this](long msg, long from, long to) { Row(*this, "OnGEMReqOffline").i(msg).i(from).i(to); });
        g.OnGEMReqOnline([this](long msg, long from, long to) { Row(*this, "OnGEMReqOnline").i(msg).i(from).i(to); });
        g.OnGEMSpoolStateChanged([this](long state, long load, long unload, const std::string& fullTime, long maxTransmit, long count, long total, long failed) { Row(*this, "OnGEMSpoolStateChanged").i(state).i(load).i(unload).s(fullTime).i(maxTransmit).i(count).i(total).i(failed); });
        g.OnGEMNotifyPerformanceWarning([this](long level) { Row(*this, "OnGEMNotifyPerformanceWarning").i(level); });
        g.OnGEMReqChangeECV([this](long msg, long count, const long* ids, std::wstring* values) { Row(*this, "OnGEMReqChangeECV").i(msg).i(count).is(ids, count).ss(values, count); });
        g.OnGEMECVChanged([this](long count, const long* ids, std::wstring* values) { Row(*this, "OnGEMECVChanged").i(count).is(ids, count).ss(values, count); });
        g.OnGEMRspAllECInfo([this](long count, const long* ids, std::wstring* names, std::wstring* values, std::wstring* defaults, std::wstring* mins, std::wstring* maxs, std::wstring* units) { Row(*this, "OnGEMRspAllECInfo").i(count).is(ids, count).ss(names, count).ss(values, count).ss(defaults, count).ss(mins, count).ss(maxs, count).ss(units, count); });
        g.OnGEMReqRemoteCommand([this](long msg, const std::string& command, long count, std::wstring* names, std::wstring* values) { Row(*this, "OnGEMReqRemoteCommand").i(msg).s(command).i(count).ss(names, count).ss(values, count); });
        g.OnGEMTerminalMessage([this](long terminal, const std::string& text) { Row(*this, "OnGEMTerminalMessage").i(terminal).s(text); });
        g.OnGEMTerminalMultiMessage([this](long terminal, long count, std::wstring* texts) { Row(*this, "OnGEMTerminalMultiMessage").i(terminal).i(count).ss(texts, count); });
        g.OnGEMReqGetDateTime([this](long msg) { Row(*this, "OnGEMReqGetDateTime").i(msg); });
        g.OnGEMRspGetDateTime([this](const std::string& time) { Row(*this, "OnGEMRspGetDateTime").s(time); });
        g.OnGEMReqDateTime([this](long msg, const std::string& time) { Row(*this, "OnGEMReqDateTime").i(msg).s(time); });
        g.OnGEMRspLoopback([this](long count, const long* values) { Row(*this, "OnGEMRspLoopback").i(count).is(values, count); });
        g.OnGEMReqPPLoadInquire([this](long msg, const std::string& recipe, long length) { Row(*this, "OnGEMReqPPLoadInquire").i(msg).s(recipe).i(length); });
        g.OnGEMRspPPLoadInquire([this](const std::string& recipe, long result) { Row(*this, "OnGEMRspPPLoadInquire").s(recipe).i(result); });
        g.OnGEMReqPPSend([this](long msg, const std::string& recipe, long length, const BYTE* body) { Row(*this, "OnGEMReqPPSend").i(msg).s(recipe).i(length).b(body, length); });
        g.OnGEMRspPPSend([this](const std::string& recipe, long result) { Row(*this, "OnGEMRspPPSend").s(recipe).i(result); });
        g.OnGEMReqPP([this](long msg, const std::string& recipe) { Row(*this, "OnGEMReqPP").i(msg).s(recipe); });
        g.OnGEMRspPP([this](const std::string& recipe, long length, const BYTE* body) { Row(*this, "OnGEMRspPP").s(recipe).i(length).b(body, length); });
        g.OnGEMReqPPDelete([this](long msg, long count, std::wstring* recipes) { Row(*this, "OnGEMReqPPDelete").i(msg).i(count).ss(recipes, count); });
        g.OnGEMReqPPList([this](long msg) { Row(*this, "OnGEMReqPPList").i(msg); });
        g.OnGEMReqPPFmtSend([this](long msg, const std::string& recipe, const std::string& model, const std::string& revision, long count, std::wstring* codes, const long* paramCounts, std::wstring* parameters) { Row(*this, "OnGEMReqPPFmtSend").i(msg).s(recipe).s(model).s(revision).i(count).ss(codes, count).is(paramCounts, count).ss(parameters, xgem::total(paramCounts, count)); });
        g.OnGEMReqPPFmtSend2([this](long msg, const std::string& recipe, const std::string& model, const std::string& revision, long count, std::wstring* codes, const long* paramCounts, std::wstring* names, std::wstring* values) { Row(*this, "OnGEMReqPPFmtSend2").i(msg).s(recipe).s(model).s(revision).i(count).ss(codes, count).is(paramCounts, count).ss(names, xgem::total(paramCounts, count)).ss(values, xgem::total(paramCounts, count)); });
        g.OnGEMRspPPFmtSend([this](const std::string& recipe, long result) { Row(*this, "OnGEMRspPPFmtSend").s(recipe).i(result); });
        g.OnGEMReqPPFmt([this](long msg, const std::string& recipe) { Row(*this, "OnGEMReqPPFmt").i(msg).s(recipe); });
        g.OnGEMRspPPFmt([this](const std::string& recipe, const std::string& model, const std::string& revision, long count, std::wstring* codes, const long* paramCounts, std::wstring* parameters) { Row(*this, "OnGEMRspPPFmt").s(recipe).s(model).s(revision).i(count).ss(codes, count).is(paramCounts, count).ss(parameters, xgem::total(paramCounts, count)); });
        g.OnGEMRspPPFmt2([this](const std::string& recipe, const std::string& model, const std::string& revision, long count, std::wstring* codes, const long* paramCounts, std::wstring* names, std::wstring* values) { Row(*this, "OnGEMRspPPFmt2").s(recipe).s(model).s(revision).i(count).ss(codes, count).is(paramCounts, count).ss(names, xgem::total(paramCounts, count)).ss(values, xgem::total(paramCounts, count)); });
        g.OnGEMRspPPFmtVerification([this](const std::string& recipe, long result) { Row(*this, "OnGEMRspPPFmtVerification").s(recipe).i(result); });
        g.OnGEMReqPPSendEx([this](long msg, const std::string& recipe, const std::string& path) { Row(*this, "OnGEMReqPPSendEx").i(msg).s(recipe).s(path); });
        g.OnGEMRspPPSendEx([this](const std::string& recipe, const std::string& path, long result) { Row(*this, "OnGEMRspPPSendEx").s(recipe).s(path).i(result); });
        g.OnGEMReqPPEx([this](long msg, const std::string& recipe, const std::string& path) { Row(*this, "OnGEMReqPPEx").i(msg).s(recipe).s(path); });
        g.OnGEMRspPPEx([this](const std::string& recipe, const std::string& path) { Row(*this, "OnGEMRspPPEx").s(recipe).s(path); });
        g.OnSECSMessageReceived([this](long obj, long stream, long function, long sys) { Row(*this, "OnSECSMessageReceived").i(obj).i(stream).i(function).i(sys); });
        g.OnGEMSecondaryMsgReceived([this](long stream, long function, long sys, const std::string& first, const std::string& second, const std::string& third) { Row(*this, "OnGEMSecondaryMsgReceived").i(stream).i(function).i(sys).s(first).s(second).s(third); });
        g.OnCMSTransferStateChanged([this](const std::string& loc, long state) { Row(*this, "OnCMSTransferStateChanged").s(loc).i(state); });
        g.OnCMSAccessModeStateChanged([this](const std::string& loc, long state) { Row(*this, "OnCMSAccessModeStateChanged").s(loc).i(state); });
        g.OnCMSReservationStateChanged([this](const std::string& loc, long state) { Row(*this, "OnCMSReservationStateChanged").s(loc).i(state); });
        g.OnCMSAssociationStateChanged([this](const std::string& loc, long state) { Row(*this, "OnCMSAssociationStateChanged").s(loc).i(state); });
        g.OnCMSCarrierIDStatusChanged([this](const std::string& loc, long state, const std::string& carrier) { Row(*this, "OnCMSCarrierIDStatusChanged").s(loc).i(state).s(carrier); });
        g.OnCMSSlotMapStatusChanged([this](const std::string& loc, long state, const std::string& carrier) { Row(*this, "OnCMSSlotMapStatusChanged").s(loc).i(state).s(carrier); });
        g.OnCMSCarrierAccessStatusChanged([this](const std::string& loc, long state, const std::string& carrier) { Row(*this, "OnCMSCarrierAccessStatusChanged").s(loc).i(state).s(carrier); });
        g.OnCMSCarrierVerifySucceeded([this](long type, const std::string& loc, const std::string& carrier, const std::string& map, long count, std::wstring* lots, std::wstring* substrates, const std::string& usage) { Row(*this, "OnCMSCarrierVerifySucceeded").i(type).s(loc).s(carrier).s(map).i(count).ss(lots, count).ss(substrates, count).s(usage); });
        g.OnCMSCarrierVerifyFailed([this](long type, const std::string& loc, const std::string& carrier, long reason) { Row(*this, "OnCMSCarrierVerifyFailed").i(type).s(loc).s(carrier).i(reason); });
        g.OnCMSCarrierIDVerifyDisplay([this](const std::string& loc, const std::string& carrier, long type, long result) { Row(*this, "OnCMSCarrierIDVerifyDisplay").s(loc).s(carrier).i(type).i(result); });
        g.OnCMSSlotMapVerifyDisplay([this](const std::string& loc, const std::string& carrier, long type, const std::string& map, const std::string& readMap, long result) { Row(*this, "OnCMSSlotMapVerifyDisplay").s(loc).s(carrier).i(type).s(map).s(readMap).i(result); });
        g.OnCMSCarrierDeleted([this](const std::string& carrier) { Row(*this, "OnCMSCarrierDeleted").s(carrier); });
        g.OnCMSCarrierReCreated([this](const std::string& loc, const std::string& carrier) { Row(*this, "OnCMSCarrierReCreated").s(loc).s(carrier); });
        g.OnCMSCarrierInStart([this](const std::string& loc, const std::string& carrier) { Row(*this, "OnCMSCarrierInStart").s(loc).s(carrier); });
        g.OnCMSSubstrateCountChanged([this](const std::string& carrier, long count) { Row(*this, "OnCMSSubstrateCountChanged").s(carrier).i(count); });
        g.OnCMSUsageChanged([this](const std::string& carrier, const std::string& usage) { Row(*this, "OnCMSUsageChanged").s(carrier).s(usage); });
        g.OnCMSCancelAllCarrierOut([this]() { Row(*this, "OnCMSCancelAllCarrierOut"); });
        g.OnCMSServiceReceived([this](long service, const std::string& loc, const std::string& carrier, const std::string& map, long count, std::wstring* lots, std::wstring* substrates, const std::string& usage) { Row(*this, "OnCMSServiceReceived").i(service).s(loc).s(carrier).s(map).i(count).ss(lots, count).ss(substrates, count).s(usage); });
        g.OnCMSReqCancelCarrier([this](long msg, const std::string& loc, const std::string& carrier) { Row(*this, "OnCMSReqCancelCarrier").i(msg).s(loc).s(carrier); });
        g.OnCMSReqCancelCarrierAtPort([this](long msg, const std::string& loc) { Row(*this, "OnCMSReqCancelCarrierAtPort").i(msg).s(loc); });
        g.OnCMSReqCancelCarrierOut([this](long msg, const std::string& carrier) { Row(*this, "OnCMSReqCancelCarrierOut").i(msg).s(carrier); });
        g.OnCMSReqCarrierIn([this](long msg, const std::string& loc, const std::string& carrier) { Row(*this, "OnCMSReqCarrierIn").i(msg).s(loc).s(carrier); });
        g.OnCMSReqCarrierOut([this](long msg, const std::string& loc, const std::string& carrier) { Row(*this, "OnCMSReqCarrierOut").i(msg).s(loc).s(carrier); });
        g.OnCMSReqCarrierRelease([this](long msg, const std::string& loc, const std::string& carrier) { Row(*this, "OnCMSReqCarrierRelease").i(msg).s(loc).s(carrier); });
        g.OnCMSReqChangeAccess([this](long msg, long mode, long count, std::wstring* locs) { Row(*this, "OnCMSReqChangeAccess").i(msg).i(mode).i(count).ss(locs, count); });
        g.OnCMSReqChangeServiceStatus([this](long msg, const std::string& loc, long state) { Row(*this, "OnCMSReqChangeServiceStatus").i(msg).s(loc).i(state); });
        g.OnCMSReqCarrierTagReadData([this](long msg, const std::string& loc, const std::string& carrier, const std::string& segment, long length) { Row(*this, "OnCMSReqCarrierTagReadData").i(msg).s(loc).s(carrier).s(segment).i(length); });
        g.OnCMSReqCarrierTagWriteData([this](long msg, const std::string& loc, const std::string& carrier, const std::string& segment, long length, const std::string& data) { Row(*this, "OnCMSReqCarrierTagWriteData").i(msg).s(loc).s(carrier).s(segment).i(length).s(data); });
        g.OnCMSRspBind([this](const std::string& loc, const std::string& carrier, long result) { Row(*this, "OnCMSRspBind").s(loc).s(carrier).i(result); });
        g.OnCMSRspCancelBind([this](const std::string& loc, const std::string& carrier, long result) { Row(*this, "OnCMSRspCancelBind").s(loc).s(carrier).i(result); });
        g.OnCMSRspProceedCarrier([this](const std::string& loc, const std::string& carrier, long count, std::wstring* lots, std::wstring* substrates, const std::string& usage, long result) { Row(*this, "OnCMSRspProceedCarrier").s(loc).s(carrier).i(count).ss(lots, count).ss(substrates, count).s(usage).i(result); });
        g.OnCMSRspCancelCarrier([this](const std::string& loc, const std::string& carrier, long result) { Row(*this, "OnCMSRspCancelCarrier").s(loc).s(carrier).i(result); });
        g.OnCMSRspCarrierIn([this](const std::string& loc, const std::string& carrier, long result) { Row(*this, "OnCMSRspCarrierIn").s(loc).s(carrier).i(result); });
        g.OnCMSRspCarrierReCreate([this](const std::string& loc, const std::string& carrier, long result) { Row(*this, "OnCMSRspCarrierReCreate").s(loc).s(carrier).i(result); });
        g.OnCMSRspChangeServiceStatus([this](const std::string& loc, long state, long result) { Row(*this, "OnCMSRspChangeServiceStatus").s(loc).i(state).i(result); });
        g.OnCMSRspChangeAccess([this](long mode, const std::string& loc, long result) { Row(*this, "OnCMSRspChangeAccess").i(mode).s(loc).i(result); });
        g.OnPJReqVerify([this](long msg, long count, std::wstring* jobs, const long* formats, const long* autos, const long* orders, const long* materialCounts, std::wstring* materials, std::wstring* slots, const long* methods, std::wstring* recipes, const long* paramCounts, std::wstring* names, std::wstring* values) { Row(*this, "OnPJReqVerify").i(msg).i(count).ss(jobs, count).is(formats, count).is(autos, count).is(orders, count).is(materialCounts, count).ss(materials, xgem::total(materialCounts, count)).ss(slots, xgem::total(materialCounts, count)).is(methods, count).ss(recipes, count).is(paramCounts, count).ss(names, xgem::total(paramCounts, count)).ss(values, xgem::total(paramCounts, count)); });
        g.OnPJCreated([this](const std::string& job, long format, long autoStart, long order, long count, std::wstring* materials, std::wstring* slots, long method, const std::string& recipe, long paramCount, std::wstring* names, std::wstring* values) { Row(*this, "OnPJCreated").s(job).i(format).i(autoStart).i(order).i(count).ss(materials, count).ss(slots, count).i(method).s(recipe).i(paramCount).ss(names, paramCount).ss(values, paramCount); });
        g.OnPJStateChanged([this](const std::string& job, long state) { Row(*this, "OnPJStateChanged").s(job).i(state); });
        g.OnPJSettingUpStart([this](const std::string& job) { Row(*this, "OnPJSettingUpStart").s(job); });
        g.OnPJManualStartDisplay([this](const std::string& job) { Row(*this, "OnPJManualStartDisplay").s(job); });
        g.OnPJDeleted([this](const std::string& job) { Row(*this, "OnPJDeleted").s(job); });
        g.OnPJReqCommand([this](long msg, const std::string& job, long command) { Row(*this, "OnPJReqCommand").i(msg).s(job).i(command); });
        g.OnPJReqSetRecipeVariable([this](long msg, const std::string& job, long paramCount, std::wstring* names, std::wstring* values) { Row(*this, "OnPJReqSetRecipeVariable").i(msg).s(job).i(paramCount).ss(names, paramCount).ss(values, paramCount); });
        g.OnPJReqSetStartMethod([this](long msg, long count, std::wstring* jobs, long autoStart) { Row(*this, "OnPJReqSetStartMethod").i(msg).i(count).ss(jobs, count).i(autoStart); });
        g.OnPJReqSetMtrlOrder([this](long msg, long order) { Row(*this, "OnPJReqSetMtrlOrder").i(msg).i(order); });
        g.OnPJRspCreate([this](const std::string& job, long result) { Row(*this, "OnPJRspCreate").s(job).i(result); });
        g.OnPJRspCommand([this](const std::string& job, long command, long result) { Row(*this, "OnPJRspCommand").s(job).i(command).i(result); });
        g.OnPJRspGetJob([this](const std::string& job, long format, long autoStart, long order, long count, std::wstring* materials, std::wstring* slots, long method, const std::string& recipe, long paramCount, std::wstring* names, std::wstring* values) { Row(*this, "OnPJRspGetJob").s(job).i(format).i(autoStart).i(order).i(count).ss(materials, count).ss(slots, count).i(method).s(recipe).i(paramCount).ss(names, paramCount).ss(values, paramCount); });
        g.OnPJRspGetAllJobID([this](long count, std::wstring* jobs) { Row(*this, "OnPJRspGetAllJobID").i(count).ss(jobs, count); });
        g.OnCJCreated([this](const std::string& job, long autoStart, long count, std::wstring* processJobs) { Row(*this, "OnCJCreated").s(job).i(autoStart).i(count).ss(processJobs, count); });
        g.OnCJStateChanged([this](const std::string& job, long state) { Row(*this, "OnCJStateChanged").s(job).i(state); });
        g.OnCJManualStartDisplay([this](const std::string& job) { Row(*this, "OnCJManualStartDisplay").s(job); });
        g.OnCJDeleted([this](const std::string& job) { Row(*this, "OnCJDeleted").s(job); });
        g.OnCJHOQJobChanged([this](const std::string& job) { Row(*this, "OnCJHOQJobChanged").s(job); });
        g.OnCJReqVerify([this](long msg, const std::string& job, long carriers, std::wstring* carrierIds, long count, std::wstring* processJobs, long order, long autoStart) { Row(*this, "OnCJReqVerify").i(msg).s(job).i(carriers).ss(carrierIds, carriers).i(count).ss(processJobs, count).i(order).i(autoStart); });
        g.OnCJReqCommand([this](long msg, const std::string& job, long command) { Row(*this, "OnCJReqCommand").i(msg).s(job).i(command); });
        g.OnCJRspCreate([this](const std::string& job, long result) { Row(*this, "OnCJRspCreate").s(job).i(result); });
        g.OnCJRspCommand([this](const std::string& job, long command, long result) { Row(*this, "OnCJRspCommand").s(job).i(command).i(result); });
        g.OnCJRspSelect([this](const std::string& job, long result) { Row(*this, "OnCJRspSelect").s(job).i(result); });
        g.OnCJRspHOQJob([this](const std::string& job, long result) { Row(*this, "OnCJRspHOQJob").s(job).i(result); });
        g.OnCJGetHOQJob([this](const std::string& job) { Row(*this, "OnCJGetHOQJob").s(job); });
        g.OnCJRspGetJob([this](const std::string& job, long autoStart, long count, std::wstring* processJobs, long result) { Row(*this, "OnCJRspGetJob").s(job).i(autoStart).i(count).ss(processJobs, count).i(result); });
        g.OnCJRspGetAllJobID([this](long count, std::wstring* jobs) { Row(*this, "OnCJRspGetAllJobID").i(count).ss(jobs, count); });
        g.OnSTSSubstLocStateChanged([this](const std::string& loc, long state) { Row(*this, "OnSTSSubstLocStateChanged").s(loc).i(state); });
        g.OnSTSBatchLocStateChanged([this](const std::string& loc, long state) { Row(*this, "OnSTSBatchLocStateChanged").s(loc).i(state); });
        g.OnSTSTransportChanged([this](const std::string& loc, const std::string& substrate, long state) { Row(*this, "OnSTSTransportChanged").s(loc).s(substrate).i(state); });
        g.OnSTSProcessingChanged([this](const std::string& loc, const std::string& substrate, long state) { Row(*this, "OnSTSProcessingChanged").s(loc).s(substrate).i(state); });
        g.OnSTSReadingChanged([this](const std::string& loc, const std::string& substrate, long state) { Row(*this, "OnSTSReadingChanged").s(loc).s(substrate).i(state); });
        g.OnSTSSubstrateCreated([this](const std::string& loc, const std::string& substrate, long type, long transport, long processing) { Row(*this, "OnSTSSubstrateCreated").s(loc).s(substrate).i(type).i(transport).i(processing); });
        g.OnSTSSubstrateDeleted([this](const std::string& substrate) { Row(*this, "OnSTSSubstrateDeleted").s(substrate); });
        g.OnSTSConfirmSucceeded([this](const std::string& loc, const std::string& substrate, const std::string& read) { Row(*this, "OnSTSConfirmSucceeded").s(loc).s(substrate).s(read); });
        g.OnSTSConfirmFailed([this](const std::string& loc, const std::string& substrate) { Row(*this, "OnSTSConfirmFailed").s(loc).s(substrate); });
        g.OnSTSConfirmDisplay([this](const std::string& loc, const std::string& substrate, const std::string& read) { Row(*this, "OnSTSConfirmDisplay").s(loc).s(substrate).s(read); });
        g.OnSTSReqCreateSubstrate([this](long msg, const std::string& loc, const std::string& substrate) { Row(*this, "OnSTSReqCreateSubstrate").i(msg).s(loc).s(substrate); });
        g.OnSTSReqCancelSubstrate([this](long msg, const std::string& loc, const std::string& substrate) { Row(*this, "OnSTSReqCancelSubstrate").i(msg).s(loc).s(substrate); });
        g.OnSTSReqUpdateSubstrate([this](long msg, const std::string& loc, const std::string& substrate, long type, long transport, long processing) { Row(*this, "OnSTSReqUpdateSubstrate").i(msg).s(loc).s(substrate).i(type).i(transport).i(processing); });
        g.OnSTSReqDeleteSubstrate([this](long msg, const std::string& loc, const std::string& substrate) { Row(*this, "OnSTSReqDeleteSubstrate").i(msg).s(loc).s(substrate); });
        g.OnSTSRspCreateSubstrate([this](const std::string& loc, const std::string& substrate, long result) { Row(*this, "OnSTSRspCreateSubstrate").s(loc).s(substrate).i(result); });
        g.OnSTSRspCancelSubstrate([this](const std::string& loc, const std::string& substrate, long result) { Row(*this, "OnSTSRspCancelSubstrate").s(loc).s(substrate).i(result); });
        g.OnSTSRspDeleteSubstrate([this](const std::string& loc, const std::string& substrate, long result) { Row(*this, "OnSTSRspDeleteSubstrate").s(loc).s(substrate).i(result); });
    }
    void functions(CXGem& g)
    {
        run("Initialize", g.Initialize(""));
        run("Start", g.Start());
        run("Stop", g.Stop());
        run("Close", g.Close());
        run("GEMSetEstablish", g.GEMSetEstablish(0));
        run("GEMSetParam", g.GEMSetParam("", ""));
        run("GEMGetParam", g.GEMGetParam("", 0));
        run("GEMReqOffline", g.GEMReqOffline());
        run("GEMReqLocal", g.GEMReqLocal());
        run("GEMReqRemote", g.GEMReqRemote());
        run("GEMReqHostOffline", g.GEMReqHostOffline());
        run("GEMRspOffline", g.GEMRspOffline(0, 0));
        run("GEMRspOnline", g.GEMRspOnline(0, 0));
        run("GEMSetVariable", g.GEMSetVariable(0, 0, 0));
        run("GEMGetVariable", g.GEMGetVariable(0, 0, 0));
        run("GEMSetVarName", g.GEMSetVarName(0, 0, 0));
        run("GEMGetVarName", g.GEMGetVarName(0, 0, 0));
        run("GEMSetVariables", g.GEMSetVariables(0, 0));
        run("GEMSetVariableEx", g.GEMSetVariableEx(0, 0));
        run("GEMGetVariables", g.GEMGetVariables(0, 0));
        run("GEMSetEvent", g.GEMSetEvent(0));
        run("GEMSetAlarm", g.GEMSetAlarm(0, 0));
        run("GEMSetEventEnable", g.GEMSetEventEnable(0, 0, 0));
        run("GEMGetEventEnable", g.GEMGetEventEnable(0, 0, 0));
        run("GEMSetAlarmEnable", g.GEMSetAlarmEnable(0, 0, 0));
        run("GEMGetAlarmEnable", g.GEMGetAlarmEnable(0, 0, 0));
        run("GEMGetAlarmInfo", g.GEMGetAlarmInfo(0, 0, 0, 0));
        run("GEMGetSVInfo", g.GEMGetSVInfo(0, 0, 0, 0));
        run("GEMSetSpecificMessage", g.GEMSetSpecificMessage(0, ""));
        run("GEMGetSpecificMessage", g.GEMGetSpecificMessage(0, ""));
        run("GEMReqStartPolling", g.GEMReqStartPolling("", 0));
        run("GEMReqStopPolling", g.GEMReqStopPolling(""));
        run("GEMRspChangeECV", g.GEMRspChangeECV(0, 0));
        run("GEMSetECVChanged", g.GEMSetECVChanged(0, 0, 0));
        run("GEMGetECVInfo", g.GEMGetECVInfo(0, 0, 0, 0, 0, 0, 0));
        run("GEMReqAllECInfo", g.GEMReqAllECInfo());
        run("GEMRspRemoteCommand", g.GEMRspRemoteCommand(0, "", 0, 0, 0, 0));
        run("GEMSetTerminalMessage", g.GEMSetTerminalMessage(0, ""));
        run("GEMReqGetDateTime", g.GEMReqGetDateTime());
        run("GEMRspGetDateTime", g.GEMRspGetDateTime(0, ""));
        run("GEMRspDateTime", g.GEMRspDateTime(0, 0));
        run("GEMReqLoopback", g.GEMReqLoopback(0, 0));
        run("GEMSetPPChanged", g.GEMSetPPChanged(0, "", 0, 0));
        run("GEMSetPPFmtChanged", g.GEMSetPPFmtChanged(0, "", "", "", 0, 0, 0, 0));
        run("GEMReqPPLoadInquire", g.GEMReqPPLoadInquire("", 0));
        run("GEMRspPPLoadInquire", g.GEMRspPPLoadInquire(0, "", 0));
        run("GEMReqPPSend", g.GEMReqPPSend("", 0, 0));
        run("GEMRspPPSend", g.GEMRspPPSend(0, "", 0));
        run("GEMReqPP", g.GEMReqPP(""));
        run("GEMRspPP", g.GEMRspPP(0, "", 0, 0));
        run("GEMRspPPDelete", g.GEMRspPPDelete(0, 0, 0, 0));
        run("GEMRspPPList", g.GEMRspPPList(0, 0, 0));
        run("GEMReqPPFmtSend", g.GEMReqPPFmtSend("", "", "", 0, 0, 0, 0));
        run("GEMReqPPFmtSend2", g.GEMReqPPFmtSend2("", "", "", 0, 0, 0, 0, 0));
        run("GEMRspPPFmtSend", g.GEMRspPPFmtSend(0, "", 0));
        run("GEMReqPPFmt", g.GEMReqPPFmt(""));
        run("GEMRspPPFmt", g.GEMRspPPFmt(0, "", "", "", 0, 0, 0, 0));
        run("GEMRspPPFmt2", g.GEMRspPPFmt2(0, "", "", "", 0, 0, 0, 0, 0));
        run("GEMReqPPFmtVerification", g.GEMReqPPFmtVerification("", 0, 0, 0, 0));
        run("GEMReqPPSendEx", g.GEMReqPPSendEx("", ""));
        run("GEMRspPPSendEx", g.GEMRspPPSendEx(0, "", "", 0));
        run("GEMReqPPEx", g.GEMReqPPEx("", ""));
        run("GEMRspPPEx", g.GEMRspPPEx(0, "", ""));
        run("MakeObject", g.MakeObject(0));
        run("SetListItem", g.SetListItem(0, 0));
        run("GetListItem", g.GetListItem(0, 0));
        run("GetCurrentItemInfo", g.GetCurrentItemInfo(0, 0, 0));
        run("GetAllStringItem", g.GetAllStringItem(0, 0));
        run("SetAllStringItem", g.SetAllStringItem(0, ""));
        run("SendSECSMessage", g.SendSECSMessage(0, 0, 0, 0));
        run("OpenGEMObject", g.OpenGEMObject(0, "", ""));
        run("GetAttrData", g.GetAttrData(0, 0, ""));
        run("CloseGEMObject", g.CloseGEMObject(0));
        run("EPTSetModuleState", g.EPTSetModuleState("", 0, "", 0, ""));
        run("EPTSetEquipmentState", g.EPTSetEquipmentState(0, 0, ""));
        run("CMSSetLPInfo", g.CMSSetLPInfo("", 0, 0, 0, 0, ""));
        run("CMSSetCarrierLocationInfo", g.CMSSetCarrierLocationInfo("", ""));
        run("CMSSetCarrierInfo", g.CMSSetCarrierInfo("", "", 0, 0, 0, "", 0, 0, 0, ""));
        run("CMSDelCarrierInfo", g.CMSDelCarrierInfo(""));
        run("CMSDelAllCarrierInfo", g.CMSDelAllCarrierInfo());
        run("CMSGetAllCarrierInfo", g.CMSGetAllCarrierInfo(0, 0));
        run("CMSSetPresenceSensor", g.CMSSetPresenceSensor("", 0));
        run("CMSSetCarrierOnOff", g.CMSSetCarrierOnOff("", 0));
        run("CMSSetPIOSignalState", g.CMSSetPIOSignalState("", 0, 0));
        run("CMSSetReadyToLoad", g.CMSSetReadyToLoad(""));
        run("CMSSetReadyToUnload", g.CMSSetReadyToUnload(""));
        run("CMSSetCarrierMovement", g.CMSSetCarrierMovement("", ""));
        run("CMSSetCarrierAccessing", g.CMSSetCarrierAccessing("", 0, ""));
        run("CMSSetCarrierID", g.CMSSetCarrierID("", "", 0));
        run("CMSSetSlotMap", g.CMSSetSlotMap("", "", "", 0));
        run("CMSSetCarrierIDStatus", g.CMSSetCarrierIDStatus("", 0));
        run("CMSSetSlotMapStatus", g.CMSSetSlotMapStatus("", 0));
        run("CMSSetSubstrateCount", g.CMSSetSubstrateCount("", 0));
        run("CMSSetUsage", g.CMSSetUsage("", ""));
        run("CMSSetCarrierOutStart", g.CMSSetCarrierOutStart("", ""));
        run("CMSSetBufferCapacityChanged", g.CMSSetBufferCapacityChanged("", "", 0, 0, 0));
        run("CMSSetMaterialArrived", g.CMSSetMaterialArrived(""));
        run("CMSReqBind", g.CMSReqBind("", "", ""));
        run("CMSReqCancelBind", g.CMSReqCancelBind("", ""));
        run("CMSReqProceedCarrier", g.CMSReqProceedCarrier("", "", "", 0, 0, 0, ""));
        run("CMSReqCancelCarrier", g.CMSReqCancelCarrier("", ""));
        run("CMSReqCarrierIn", g.CMSReqCarrierIn("", ""));
        run("CMSReqCarrierReCreate", g.CMSReqCarrierReCreate("", ""));
        run("CMSReqChangeServiceStatus", g.CMSReqChangeServiceStatus("", 0));
        run("CMSReqChangeAccess", g.CMSReqChangeAccess(0, ""));
        run("CMSRspCancelCarrier", g.CMSRspCancelCarrier(0, "", "", 0, 0, 0, 0));
        run("CMSRspCancelCarrierAtPort", g.CMSRspCancelCarrierAtPort(0, "", 0, 0, 0, 0));
        run("CMSRspCancelCarrierOut", g.CMSRspCancelCarrierOut(0, "", 0, 0, 0, 0));
        run("CMSRspCarrierIn", g.CMSRspCarrierIn(0, "", "", 0, 0, 0, 0));
        run("CMSRspCarrierOut", g.CMSRspCarrierOut(0, "", "", 0, 0, 0, 0));
        run("CMSRspCarrierRelease", g.CMSRspCarrierRelease(0, "", "", 0, 0, 0, 0));
        run("CMSRspChangeAccess", g.CMSRspChangeAccess(0, 0, 0, 0, 0, 0, 0));
        run("CMSRspChangeServiceStatus", g.CMSRspChangeServiceStatus(0, "", 0, 0, 0, 0, 0));
        run("CMSRspCarrierTagReadData", g.CMSRspCarrierTagReadData(0, "", "", "", 0, 0, 0, 0));
        run("CMSRspCarrierTagWriteData", g.CMSRspCarrierTagWriteData(0, "", "", 0, 0, 0, 0));
        run("GetCarrierID", g.GetCarrierID(0, 0, 0));
        run("GetCarrierLocID", g.GetCarrierLocID(0, 0, 0));
        run("GetCarrierIDStatus", g.GetCarrierIDStatus(0, 0, 0));
        run("GetCarrierSlotMapStatus", g.GetCarrierSlotMapStatus(0, 0, 0));
        run("GetCarrierAccessingStatus", g.GetCarrierAccessingStatus(0, 0, 0));
        run("GetCarrierContentsMapCount", g.GetCarrierContentsMapCount(0, 0, 0));
        run("GetCarrierContentsMap", g.GetCarrierContentsMap(0, 0, 0, 0, 0));
        run("GetCarrierSlotMap", g.GetCarrierSlotMap(0, 0, 0));
        run("GetCarrierUsage", g.GetCarrierUsage(0, 0, 0));
        run("GetCarrierClose", g.GetCarrierClose(0));
        run("PJReqCreate", g.PJReqCreate("", 0, 0, 0, 0, 0, 0, 0, "", 0, 0, 0));
        run("PJReqCommand", g.PJReqCommand(0, ""));
        run("PJReqGetJob", g.PJReqGetJob(""));
        run("PJReqGetAllJobID", g.PJReqGetAllJobID());
        run("PJSettingUpStart", g.PJSettingUpStart(""));
        run("PJSettingUpCompt", g.PJSettingUpCompt(""));
        run("PJSetState", g.PJSetState("", 0));
        run("PJSetJobInfo", g.PJSetJobInfo("", 0, 0, 0, 0, 0, 0, 0, "", 0, 0, 0));
        run("PJDelJobInfo", g.PJDelJobInfo(""));
        run("PJDelAllJobInfo", g.PJDelAllJobInfo());
        run("PJGetAllJobInfo", g.PJGetAllJobInfo(0, 0));
        run("PJRspVerify", g.PJRspVerify(0, 0, 0, 0, 0, 0, 0));
        run("PJRspCommand", g.PJRspCommand(0, 0, "", 0, 0, 0, 0));
        run("PJRspSetRcpVariable", g.PJRspSetRcpVariable(0, "", 0, 0, 0, 0));
        run("PJRspSetStartMethod", g.PJRspSetStartMethod(0, 0, 0, 0, 0, 0, 0));
        run("PJRspSetMtrlOrder", g.PJRspSetMtrlOrder(0, 0));
        run("GetPRJobID", g.GetPRJobID(0, 0, 0));
        run("GetPRJobState", g.GetPRJobState(0, 0, 0));
        run("GetPRJobAutoStart", g.GetPRJobAutoStart(0, 0, 0));
        run("GetPRJobMtrlOrder", g.GetPRJobMtrlOrder(0, 0, 0));
        run("GetPRJobMtrlFormat", g.GetPRJobMtrlFormat(0, 0, 0));
        run("GetPRJobCarrierCount", g.GetPRJobCarrierCount(0, 0, 0));
        run("GetPRJobCarrier", g.GetPRJobCarrier(0, 0, 0, 0, 0));
        run("GetPRJobRcpID", g.GetPRJobRcpID(0, 0, 0));
        run("GetPRJobRcpParamCount", g.GetPRJobRcpParamCount(0, 0, 0));
        run("GetPRJobRcpParam", g.GetPRJobRcpParam(0, 0, 0, 0, 0));
        run("GetPRJobClose", g.GetPRJobClose(0));
        run("CJReqCreate", g.CJReqCreate("", 0, 0, 0));
        run("CJReqCommand", g.CJReqCommand("", 0, "", ""));
        run("CJReqSelect", g.CJReqSelect(""));
        run("CJReqHOQJob", g.CJReqHOQJob(""));
        run("CJGetHOQJob", g.CJGetHOQJob());
        run("CJReqGetJob", g.CJReqGetJob(""));
        run("CJReqGetAllJobID", g.CJReqGetAllJobID());
        run("CJSetJobInfo", g.CJSetJobInfo("", 0, 0, 0, 0));
        run("CJDelJobInfo", g.CJDelJobInfo(""));
        run("CJDelAllJobInfo", g.CJDelAllJobInfo());
        run("CJGetAllJobInfo", g.CJGetAllJobInfo(0, 0));
        run("CJRspVerify", g.CJRspVerify(0, "", 0, 0, 0, 0));
        run("CJRspCommand", g.CJRspCommand(0, "", 0, 0, 0, 0));
        run("GetCtrlJobID", g.GetCtrlJobID(0, 0, 0));
        run("GetCtrlJobState", g.GetCtrlJobState(0, 0, 0));
        run("GetCtrlJobStartMethod", g.GetCtrlJobStartMethod(0, 0, 0));
        run("GetCtrlJobPRJobCount", g.GetCtrlJobPRJobCount(0, 0, 0));
        run("GetCtrlJobPRJobIDs", g.GetCtrlJobPRJobIDs(0, 0, 0, 0));
        run("GetCtrlJobClose", g.GetCtrlJobClose(0));
        run("STSSetSubstLocationInfo", g.STSSetSubstLocationInfo("", ""));
        run("STSSetBatchLocationInfo", g.STSSetBatchLocationInfo("", ""));
        run("STSSetSubstrateInfo", g.STSSetSubstrateInfo("", "", 0, 0, 0));
        run("STSDelSubstrateInfo", g.STSDelSubstrateInfo(""));
        run("STSDelAllSubstrateInfo", g.STSDelAllSubstrateInfo());
        run("STSGetAllSubstrateInfo", g.STSGetAllSubstrateInfo(0, 0));
        run("STSSetTransport", g.STSSetTransport("", "", 0));
        run("STSSetBatchTransport", g.STSSetBatchTransport(0, 0, 0, 0));
        run("STSSetProcessing", g.STSSetProcessing("", "", 0));
        run("STSSetBatchProcessing", g.STSSetBatchProcessing(0, 0, 0, 0));
        run("STSSetSubstrateID", g.STSSetSubstrateID("", "", "", 0));
        run("STSSetMaterialArrived", g.STSSetMaterialArrived(""));
        run("STSReqCreateSubstrate", g.STSReqCreateSubstrate("", ""));
        run("STSReqProceedSubstrate", g.STSReqProceedSubstrate("", "", ""));
        run("STSReqCancelSubstrate", g.STSReqCancelSubstrate("", ""));
        run("STSReqDeleteSubstrate", g.STSReqDeleteSubstrate("", ""));
        run("STSRspCreateSubstrate", g.STSRspCreateSubstrate(0, "", "", 0, 0, 0, 0));
        run("STSRspCancelSubstrate", g.STSRspCancelSubstrate(0, "", "", 0, 0, 0, 0));
        run("STSRspUpdateSubstrate", g.STSRspUpdateSubstrate(0, "", "", 0, 0, 0, 0));
        run("STSRspDeleteSubstrate", g.STSRspDeleteSubstrate(0, "", "", 0));
        run("GetSubstrateID", g.GetSubstrateID(0, 0, 0));
        run("GetSubstrateState", g.GetSubstrateState(0, 0, 0, 0, 0));
        run("GetSubstrateLocID", g.GetSubstrateLocID(0, 0, 0));
        run("GetSubstrateClose", g.GetSubstrateClose(0));
        run("SetBinaryItem", g.SetBinaryItem(0, 0, 0)); run("GetBinaryItem", g.GetBinaryItem(0, 0, 0, 0));
        run("SetBoolItem", g.SetBoolItem(0, 0, 0)); run("GetBoolItem", g.GetBoolItem(0, 0, 0, 0));
        run("SetUint1Item", g.SetUint1Item(0, 0, 0)); run("GetUint1Item", g.GetUint1Item(0, 0, 0, 0));
        run("SetUint2Item", g.SetUint2Item(0, 0, 0)); run("GetUint2Item", g.GetUint2Item(0, 0, 0, 0));
        run("SetUint4Item", g.SetUint4Item(0, 0, 0)); run("GetUint4Item", g.GetUint4Item(0, 0, 0, 0));
        run("SetUint8Item", g.SetUint8Item(0, 0, 0)); run("GetUint8Item", g.GetUint8Item(0, 0, 0, 0));
        run("SetInt1Item", g.SetInt1Item(0, 0, 0)); run("GetInt1Item", g.GetInt1Item(0, 0, 0, 0));
        run("SetInt2Item", g.SetInt2Item(0, 0, 0)); run("GetInt2Item", g.GetInt2Item(0, 0, 0, 0));
        run("SetInt4Item", g.SetInt4Item(0, 0, 0)); run("GetInt4Item", g.GetInt4Item(0, 0, 0, 0));
        run("SetInt8Item", g.SetInt8Item(0, 0, 0)); run("GetInt8Item", g.GetInt8Item(0, 0, 0, 0));
        run("SetFloat4Item", g.SetFloat4Item(0, 0, 0)); run("GetFloat4Item", g.GetFloat4Item(0, 0, 0, 0));
        run("SetFloat8Item", g.SetFloat8Item(0, 0, 0)); run("GetFloat8Item", g.GetFloat8Item(0, 0, 0, 0));
    }
};
