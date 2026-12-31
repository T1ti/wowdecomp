#if defined(WOWDECOMP_ARCH_32)

#include <winsock2.h>
#include <windows.h>
#include "WoW/Source/WowServices/WowConnectionNet.h"
#include "Engine/Source/Storm/H/storm.h"

// VERIFY: 55df08d6 auto
// OFFSET: 0x004697E0
void WowConnectionNet::PlatformChangeState(WowConnection* conn, WOW_CONN_STATE oldState) {
    long networkEvents = 0;

    switch (conn->GetState()) {
        case WOWC_CONNECTING:
            networkEvents = FD_CONNECT | FD_CLOSE | FD_WRITE;
            break;

        case WOWC_LISTENING:
            networkEvents = FD_ACCEPT;
            break;

        case WOWC_CONNECTED:
            networkEvents = conn->m_sendList.Head() || conn->m_notifyWriteReady ? FD_READ | FD_WRITE | FD_CLOSE : FD_READ | FD_CLOSE;
            break;
    }

    // 3.0 checks the event only for the three states above.
    if (networkEvents) {
        STORM_ASSERT(conn->m_event != ((HANDLE)0)); // 3.0: "conn->m_event != ((HANDLE)0)"
    }

    if (conn->m_event && conn->m_sock >= 0) {
        WSAEventSelect(conn->m_sock, conn->m_event, networkEvents);
    }

    SetEvent(this->m_event);
}

// VERIFY: acc51124 manual
// OFFSET: 0x00469860
void WowConnectionNet::PlatformRun() {
    this->m_networkStarted = true;

    DWORD timeout = 500;

    if (this->m_stop) {
        return;
    }

    do {
        WowConnection* socks[MAXIMUM_WAIT_OBJECTS];
        HANDLE handles[MAXIMUM_WAIT_OBJECTS];

        this->m_connectionsLock.Enter();

        socks[0] = nullptr;
        handles[0] = this->m_event;
        DWORD count = 1;

        for (WowConnection* conn = this->m_connections.Head(); conn; conn = this->m_connections.Next(conn)) {
            if (conn->m_serviceCount) {
                continue;
            }

            STORM_ASSERT(conn->m_event); // 3.0: "conn->m_event"
            HANDLE event = conn->m_event;

            switch (conn->GetState()) {
                case WOWC_CONNECTING:
                    WSAEventSelect(conn->m_sock, event, FD_CONNECT | FD_CLOSE);
                    break;

                case WOWC_LISTENING:
                    WSAEventSelect(conn->m_sock, event, FD_ACCEPT);
                    break;

                case WOWC_CONNECTED:
                    WSAEventSelect(conn->m_sock, event, (conn->m_sendList.Head() || conn->m_notifyWriteReady ? FD_WRITE : 0) | FD_READ | FD_CLOSE);
                    break;

                case WOWC_DISCONNECTING:
                    timeout = 0;
                    break;

                default:
                    continue;
            }

            if (count < MAXIMUM_WAIT_OBJECTS) {
                conn->m_refCount.Increment();
                handles[count] = event;
                socks[count] = conn;
                count++;

                if (!conn->m_lagTestRecvList.IsEmpty()) {
                    timeout = 0;
                }
            }
        }

        this->m_connectionsLock.Leave();

        DWORD result = WaitForMultipleObjects(count, handles, FALSE, timeout);

        if (result < count) {
            if (result == WAIT_OBJECT_0) {
                ResetEvent(this->m_event);
            }

            for (DWORD i = 1; i < count; i++) {
                WowConnection* conn = socks[i];
                STORM_ASSERT(conn); // 3.0: "conn"

                WSANETWORKEVENTS networkEvents;
                WSAEnumNetworkEvents(conn->m_sock, handles[i], &networkEvents);

                uint32_t flags = 0;

                if (networkEvents.lNetworkEvents & (FD_READ | FD_ACCEPT | FD_CLOSE)) {
                    flags = SERVICE_READS;
                }

                if (networkEvents.lNetworkEvents & (FD_WRITE | FD_CONNECT | FD_CLOSE)) {
                    flags |= SERVICE_WRITES;
                }

                if (conn->GetState() == WOWC_DISCONNECTING) {
                    flags |= SERVICE_DISCONNECT;
                }

                if (WowConnection::s_lagTestDelayMin || WowConnection::s_lagTestDelayMax) {
                    flags |= SERVICE_WRITES | SERVICE_READS;
                    timeout = 10;
                } else {
                    timeout = 500;
                }

                if (flags) {
                    this->SignalWorker(conn, flags);
                }
            }
        }

        for (DWORD i = 1; i < count; i++) {
            STORM_ASSERT(socks[i]); // 3.0: "socks[i]"
            socks[i]->Release();
        }
    } while (!this->m_stop);
}

// VERIFY: 10cfb4a7 auto
// OFFSET: 0x004696E0
void WowConnectionNet::PlatformInit(bool useEngine) {
    WSADATA data;

    if (!WSAStartup(MAKEWORD(2, 2), &data) && data.wVersion == MAKEWORD(2, 2)) {
        this->m_event = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    }
}

// VERIFY: a9bf6993 auto
// OFFSET: 0x00469740
void WowConnectionNet::PlatformDestruct(WowConnection* conn) {
    if (conn->m_event) {
        WSACloseEvent(conn->m_event);
        conn->m_event = nullptr;
    }
}

// VERIFY: 2fa3865c auto
// OFFSET: 0x00469770
void WowConnectionNet::PlatformWorkerReady() {
    SetEvent(this->m_event);
}

// VERIFY: 20a6eddf auto
// OFFSET: 0x00469780
void WowConnectionNet::PlatformAdd(WowConnection* conn) {
    if (!conn->m_event) {
        conn->m_event = WSACreateEvent();
        STORM_ASSERT(conn->m_event != ((HANDLE)0)); // 3.0: "conn->m_event != ((HANDLE)0)"
    }

    BOOL noDelay = TRUE;
    int32_t ret = setsockopt(conn->m_sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&noDelay), sizeof(noDelay));
    STORM_ASSERT(ret == 0); // 3.0: "ret == 0"

    SetEvent(this->m_event);
}

// VERIFY: 0881760b auto
// OFFSET: 0x004697D0
void WowConnectionNet::PlatformRemove(WowConnection* conn) {
    SetEvent(this->m_event);
}

// VERIFY: 9306efd9 manual
// OFFSET: 0x005EEB70
void WowConnectionNet::PlatformStop() {
}

// VERIFY: ed77cfe3 auto
// OFFSET: 0x00469730
void WowConnectionNet::PlatformDestroy() {
    WSACleanup();
}

#endif
