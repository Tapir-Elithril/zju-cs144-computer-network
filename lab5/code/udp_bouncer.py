import socket
import select
import sys

def main():
    # 监听所有本地网卡的 3000 端口（因为客户端和服务端的 3000 都发往这里）
    listen_port = 3000
    try:
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sock.bind(('0.0.0.0', listen_port))
    except Exception as e:
        print(f"无法绑定端口 {listen_port}: {e}")
        print("请确保没有其他程序（如之前的 lab4）占用该端口。")
        sys.exit(1)

    print(f"[*] Bouncer 已启动，正在监听 UDP 端口 {listen_port}...")
    print("[*] 等待客户端和服务端发送空包注册...")

    client_addr = None
    server_addr = None

    while True:
        # 使用 select 处理非阻塞读取
        readable, _, _ = select.select([sock], [], [], 1.0)
        if not readable:
            continue

        try:
            data, addr = sock.recvfrom(65535)
        except Exception as e:
            print(f"接收错误: {e}")
            continue

        # 1. 处理空包注册（客户端和服务端启动时都会连发3个空包）
        if len(data) == 0:
            if client_addr is None:
                client_addr = addr
                print(f"[+] 注册 Client 地址: {addr}")
            elif server_addr is None and addr != client_addr:
                server_addr = addr
                print(f"[+] 注册 Server 地址: {addr}")
            elif addr != client_addr and addr != server_addr:
                # 如果出现第三个地址，可能是重启了服务，直接更新
                server_addr = addr
                print(f"[*] 更新 Server 地址为: {addr}")
            continue

        # 2. 转发非空数据载荷
        if client_addr is None or server_addr is None:
            # 还没注册完就发数据，丢弃并提示
            continue

        if addr == client_addr and server_addr:
            # 收到来自 Client 的数据，转发给 Server
            sock.sendto(data, server_addr)
        elif addr == server_addr and client_addr:
            # 收到来自 Server 的数据，转发给 Client
            sock.sendto(data, client_addr)
        else:
            # 来自未知地址的数据
            print(f"[?] 收到来自未知地址 {addr} 的数据，已忽略")

if __name__ == '__main__':
    main()