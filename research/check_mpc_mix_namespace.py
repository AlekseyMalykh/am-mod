"""Run under unshare -n as root; all IP changes stay in this disposable namespace."""
import array,json,os,pathlib,socket,subprocess,sys,tempfile,time
if len(sys.argv)>1 and sys.argv[1]=='child':
    sockpath,result,parent=sys.argv[2:]
    own=os.readlink('/proc/self/ns/net');assert own!=parent
    channel=socket.socket(socket.AF_UNIX);channel.connect(sockpath)
    data,ancillary,flags,_=channel.recvmsg(1,socket.CMSG_SPACE(4));assert data==b'M' and not(flags&socket.MSG_CTRUNC)
    ids=array.array('i');ids.frombytes(ancillary[0][2]);assert len(ids)==1
    listener=socket.socket(fileno=ids[0]);assert listener.getsockname()==('192.168.155.1',8787)
    listener.settimeout(8);connection,peer=listener.accept();request=connection.recv(4096)
    assert request.startswith(b'GET /api/health HTTP/1.1')
    connection.sendall(b'HTTP/1.1 200 OK\r\nContent-Length: 11\r\n\r\n{"ok":true}');connection.close()
    pathlib.Path(result).write_text(json.dumps(dict(passed=True,parent_namespace=parent,child_namespace=own,listener_address=listener.getsockname(),peer=peer)))
    sys.exit(0)
out=pathlib.Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
subprocess.run(['ip','link','set','lo','up'],check=True)
subprocess.run(['ip','addr','add','192.168.155.1/32','dev','lo'],check=True)
with tempfile.TemporaryDirectory(prefix='am-mix-ns-') as tmp:
    path=str(pathlib.Path(tmp)/'socket');result=str(out/'namespace-verification.json')
    broker=subprocess.Popen(['/home/user/am-mod-mix-broker-host',path]);child=None
    try:
        for _ in range(100):
            if pathlib.Path(path).exists():break
            time.sleep(.02)
        assert broker.poll() is None
        child=subprocess.Popen(['unshare','-n','--',sys.executable,__file__,'child',path,result,os.readlink('/proc/self/ns/net')])
        for _ in range(100):
            try:connection=socket.create_connection(('192.168.155.1',8787),timeout=.2);break
            except OSError:time.sleep(.02)
        else:raise AssertionError('No USB listener')
        connection.settimeout(8);connection.sendall(b'GET /api/health HTTP/1.1\r\nHost: 192.168.155.1\r\n\r\n')
        reply=connection.recv(4096);assert b'{"ok":true}' in reply
        assert child.wait(timeout=10)==0
        print('PASS host USB listener reaches isolated application through SCM_RIGHTS; IP setup was confined to disposable test namespace')
    finally:
        if child and child.poll() is None:child.kill();child.wait()
        broker.terminate();broker.wait(timeout=5)
