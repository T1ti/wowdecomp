#include "WowConnectionNet.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Storm/H/storm.h"

// VERIFY: 1491f4aa auto
// OFFSET: 0x00469060
uint32_t STORMAPI WowConnectionNet::NetworkThreadProc(void* param) {
    WowConnectionNet* network = static_cast<WowConnectionNet*>(param);
    network->PlatformRun();
    network->m_stopEvent.Set();

    return 0;
}

// VERIFY: d0e3b08a auto
// OFFSET: 0x00469300
uint32_t STORMAPI WowConnectionNet::WorkerThreadProc(void* param) {
    WowConnectionNet::WORKER* worker = static_cast<WowConnectionNet::WORKER*>(param);
    worker->owner->RunWorker(worker->index);

    return 0;
}

// INLINED
WowConnectionNet::WORKER::WORKER() : event(0, 0) {
}

// VERIFY: 87918bed manual
// OFFSET: 0x00469320
void WowConnectionNet::Start() {
    char name[32];
    uint32_t i = 0;

    for (; static_cast<int32_t>(i) < this->m_numWorkers; i++) {
        WowConnectionNet::WORKER& worker = this->m_workers[i];
        worker.index = i;
        worker.serviceConn = nullptr;
        worker.quit = false;
        worker.owner = this;
        worker.lastTime = OsGetAsyncTimeMs();
        SStrPrintf(name, sizeof(name), "NetThread %d", i);
        SThread::Create(WorkerThreadProc, &worker, worker.thread, name, 0);
    }

    for (; i < sizeof(this->m_workers) / sizeof(this->m_workers[0]); i++) {
        WowConnectionNet::WORKER& worker = this->m_workers[i];
        worker.index = 0;
        worker.serviceConn = nullptr;
        worker.quit = true;
        worker.owner = this;
    }

    SStrPrintf(name, sizeof(name), "Network");
    this->m_networkStarted = false;
    SThread::Create(NetworkThreadProc, this, this->m_thread, name, 0);

    while (!this->m_networkStarted) {
        OsSleep(100);
    }
}

// VERIFY: c90eb59b auto
// OFFSET: 0x00468FF0
void WowConnectionNet::Service(WowConnection* connection, uint32_t flags) {
    do {
        if (flags & SERVICE_WRITES) {
            connection->DoWrites();
        }

        if (flags & SERVICE_READS) {
            connection->DoReads();
        }

        if (flags & SERVICE_EXCEPTIONS) {
            connection->DoExceptions();
        }

        if (flags & SERVICE_DISCONNECT) {
            connection->DoDisconnect();
        }

        this->m_connectionsLock.Enter();
        flags = connection->m_serviceFlags;
        connection->m_serviceFlags = 0;
        this->m_connectionsLock.Leave();
    } while (flags);
}

// VERIFY: 3c6bf49d auto
// OFFSET: 0x00469160
void WowConnectionNet::RunWorker(int32_t id) {
    if (this->m_threadInit) {
        this->m_threadInit();
    }

    this->m_workerSemaphore.Signal(1);

    WowConnectionNet::WORKER& worker = this->m_workers[id];

    while (true) {
        do {
            worker.lastTime = OsGetAsyncTimeMs();
        } while (worker.event.Wait(1000));

        if (worker.quit) {
            break;
        }

        STORM_ASSERT(m_workers[id].serviceConn);
        uint32_t serviceFlags = worker.serviceConn->m_serviceFlags;
        worker.serviceConn->m_serviceFlags = 0;
        this->Service(worker.serviceConn, serviceFlags);
        STORM_ASSERT(m_workers[id].serviceConn->m_serviceCount == 1);

        worker.lock.Enter();
        InterlockedExchangeAdd(reinterpret_cast<volatile LONG*>(&worker.serviceConn->m_serviceCount), -1);
        worker.serviceConn->Release();
        worker.serviceConn = nullptr;
        worker.lock.Leave();

        this->m_workerSemaphore.Signal(1);
        this->PlatformWorkerReady();
    }
}

// VERIFY: d5522788 manual
// OFFSET: 0x00469220
void WowConnectionNet::SignalWorker(WowConnection* conn, uint32_t flags) {
    if (this->m_workerSemaphore.Wait(500)) {
        return;
    }

    conn->m_refCount.Increment();
    conn->m_serviceFlags = flags;
    STORM_ASSERT(conn->m_serviceCount == 0);
    InterlockedExchangeAdd(reinterpret_cast<volatile LONG*>(&conn->m_serviceCount), 1);

    int32_t i = 0;
    for (; i < this->m_numWorkers; i++) {
        WowConnectionNet::WORKER& worker = this->m_workers[i];
        worker.lock.Enter();

        if (!worker.serviceConn) {
            worker.serviceConn = conn;
            worker.lock.Leave();
            worker.event.Set();
            return;
        }

        STORM_ASSERT(m_workers[i].serviceConn != conn);
        worker.lock.Leave();
    }

    STORM_ASSERT(i < m_numWorkers);
}

// VERIFY: e172a3d8 manual
// OFFSET: 0x004692C0
void WowConnectionNet::Delete(WowConnection* connection) {
    this->m_connectionsLock.Enter();

    if (!connection->m_refCount.m_value) {
        delete connection;
    }

    this->m_connectionsLock.Leave();
}

// VERIFY: da8d942b manual
// OFFSET: 0x004695F0
WowConnectionNet::WowConnectionNet(int32_t numThreads, void (*threadInit)()) : m_stopEvent(1, 0), m_workerSemaphore(0, numThreads), m_serviceSemaphore(0, 0x7FFFFFFF) {
    this->m_numWorkers = numThreads;
    this->m_threadInit = threadInit;
    this->m_stop = false;
}

// VERIFY: 88d38822 manual
// OFFSET: 0x00469420
void WowConnectionNet::Add(WowConnection* connection) {
    this->m_connectionsLock.Enter();

    if (!this->m_connections.IsLinked(connection)) {
        this->m_connections.LinkToTail(connection);
        this->PlatformAdd(connection);
    }

    this->m_connectionsLock.Leave();
}

// VERIFY: f12734a2 manual
// OFFSET: 0x00469470
void WowConnectionNet::Remove(WowConnection* connection) {
    this->m_connectionsLock.Enter();

    if (this->m_connections.IsLinked(connection)) {
        this->m_connections.UnlinkNode(connection);
    }

    this->PlatformRemove(connection);
    this->m_connectionsLock.Leave();
}

// VERIFY: eb055e2d manual
// OFFSET: 0x00469080
void WowConnectionNet::Stop() {
    this->m_stop = true;
    this->PlatformStop();
    this->PlatformWorkerReady();

    if (this->m_stopEvent.Wait(10000)) {
        ConsolePrintf("Main network thread did not send stop event normally");
    }

    if (this->m_thread.Wait(5000)) {
        ConsolePrintf("Main network thread did not exit normally");
    }

    for (int32_t i = 0; i < this->m_numWorkers; i++) {
        WowConnectionNet::WORKER& worker = this->m_workers[i];
        worker.quit = true;
        worker.event.Set();
        this->m_serviceSemaphore.Signal(1);

        if (worker.thread.Wait(10000)) {
            ConsolePrintf("Network thread %d did not exit normally", i);
        } else if (worker.serviceConn) {
            InterlockedExchangeAdd(reinterpret_cast<volatile LONG*>(&worker.serviceConn->m_serviceCount), -1);
            worker.serviceConn->Release();
            worker.serviceConn = nullptr;
        }
    }
}

// VERIFY: 91633125 manual
// OFFSET: 0x004694C0
WowConnectionNet::~WowConnectionNet() {
}
