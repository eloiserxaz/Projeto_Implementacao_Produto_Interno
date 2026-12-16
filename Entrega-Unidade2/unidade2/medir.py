"""Compara todas as saídas com o matmul_o3 original, fora do tempo medido."""
from pathlib import Path
from tempfile import TemporaryDirectory
from datetime import datetime
from statistics import mean, stdev
from math import sqrt
from random import Random
from array import array
import subprocess, os, sys, struct, re, csv, shutil, hashlib

raiz = Path(__file__).resolve().parent
os.chdir(raiz)
modo, lado, threads = sys.argv[1:]
n = int(lado)
if modo not in ("verificar", "local", "mpi") or not (1 <= n <= 46340) or int(threads)<1:
    raise SystemExit("Use make verificar, make local ou make mpi com N e THREADS positivos.")
os.environ.update(OMP_NUM_THREADS=threads, OMP_DYNAMIC="FALSE", LC_ALL="C")
teste = modo == "verificar"
M, K, N = (101,79,91) if teste else (n,n,n)
comandos = {"seq": ["../bin/matmul_o3"]}
if modo != "mpi":
    comandos.update(cache=["./matmul_local","cache"], omp=["./matmul_local","omp"])
if modo != "local":
    opcoes = ["--oversubscribe"] if teste else [
        "--hostfile", "hosts.txt", "--map-by", "ppr:1:node"]
    if not teste and not Path("hosts.txt").exists():
        raise SystemExit("Configure três máquinas em hosts.txt antes de make mpi. Veja README.md.")
    comandos["mpi"] = ["mpirun",*opcoes,"-np","3",str(raiz/"matmul_mpi")]

def gerar(nome, m, k, seed):
    # inteiros pequenos em float para que as somas sejam exatas
    rng = Random(seed)
    with nome.open("wb") as f:
        f.write(struct.pack("=QQ",m,k))
        for _ in range(m):
            array("f",(rng.randrange(-3,4) for j in range(k))).tofile(f)

def assinatura(path):
    with path.open("rb") as f:
        h = hashlib.sha256()
        for bloco in iter(lambda: f.read(1048576), b""):
            h.update(bloco)
        return h.digest()

def executar(v):
    r = subprocess.run([*comandos[v],a,b,c],capture_output=True,text=True)
    if r.returncode:
        raise SystemExit(f"Falha em {v}: {r.stderr}\n{r.stdout}")
    dados = re.search(r"TEMPO_IO: ([0-9.]+) \| TEMPO_COMP: ([0-9.]+) \| GFLOPS: ([0-9.]+)",r.stdout)
    if not dados:
        raise SystemExit("Saída inesperada de "+v+"\n"+r.stdout+r.stderr)
    io,tempo,gflops = map(float,dados.groups())
    if not teste and tempo<=0:
        raise SystemExit("Tempo abaixo da resolução. Escolha uma ordem maior.")
    if v == "omp" and f"THREADS={threads}" not in r.stderr.splitlines():
        raise SystemExit("Número de threads diferente do solicitado. "+r.stderr)
    hosts = ""
    if v=="mpi":
        pares = sorted(re.findall(r"RANK=(\d+) HOST=(\S+)", r.stderr))
        if [p[0] for p in pares] != ["0","1","2"]:
            raise SystemExit("Não foi possível confirmar os três processos. "+r.stderr)
        hosts = " ".join(f"{i}={s}" for i,s in pares)
        if not teste and len({s for _,s in pares})!=3:
            raise SystemExit("MPI precisa de três hospedeiros com nomes distintos. "+hosts)
    if c.stat().st_size != 16+4*M*N:
        raise SystemExit("Tamanho incorreto da saída.")
    with c.open("rb") as arq:
        if struct.unpack("=QQ",arq.read(16)) != (M,N):
            raise SystemExit("Cabeçalho de saída incorreto.")
    return io,tempo,gflops,hosts,assinatura(c)

with TemporaryDirectory(prefix="matrizes-",dir=raiz) as temp:
    a,b,c = (Path(temp)/nome for nome in ("A.bin","B.bin","C.bin"))
    gerar(a,M,K,42)
    gerar(b,K,N,2026)
    print(f"A = {M} x {K}, B = {K} x {N}. Conferindo os arquivos binários...",flush=True)
    for v in comandos:
        c.unlink(missing_ok=True)
        io,tempo,gflops,hosts,digest = executar(v)
        if v=="seq":
            referencia=digest
            print("OK: referência da 1ª unidade (matmul_o3)")
        elif digest!=referencia:
            raise SystemExit(f"ERRO: {v} difere da referência.")
        else:
            print(f"OK: {v} coincide com a referência. {hosts}",flush=True)
    if teste:
        print("VERIFICAÇÃO CONCLUÍDA. MPI testado apenas localmente.")
        sys.exit(0)

    pasta = Path("resultados") / (datetime.now().strftime("%Y%m%d-%H%M%S-%f")+f"-{modo}-{n}")
    pasta.mkdir(parents=True)
    shutil.copyfile("cache.h",pasta/"cache.h")
    for cmd,arq in [(["lscpu"],"cpu"),(["gcc","--version"],"gcc"),(["free","-h"],"ram"),
                    (["mpirun","--version"],"mpi"),(["uname","-srmo"],"sistema"),
                    (["git","rev-parse","HEAD"],"commit")]:
        if shutil.which(cmd[0]):
            proc=subprocess.run(cmd,capture_output=True,text=True)
            if not proc.returncode:
                (pasta/(arq+".txt")).write_text(proc.stdout)
    (pasta/"referencia.sha256").write_text(referencia.hex()+"\n")
    leituras={v:[] for v in comandos}
    with (pasta/"tempos.csv").open("w",newline="") as f:
        w=csv.writer(f)
        w.writerow(["versao","M","K","N","threads","processos","rodada","io_s","tempo_comp_s","gflops","hosts_mpi"])
        for rep in range(1,36):
            ordem=list(comandos)
            Random(rep).shuffle(ordem)
            for v in ordem:
                c.unlink(missing_ok=True)
                io,tempo,gflops,hosts,digest = executar(v)
                if digest!=referencia:
                    raise SystemExit(f"Divergência em {v} na rodada {rep}.")
                w.writerow([v,M,K,N,threads if v=="omp" else 1,3 if v=="mpi" else 1,rep,io,tempo,gflops,hosts])
                leituras[v].append(tempo)
                f.flush()
            print(f"Rodada {rep}/35 validada.",flush=True)
    with (pasta/"resumo.csv").open("w",newline="") as f:
        w=csv.writer(f)
        w.writerow(["versao","N","n","media_s","desvio_s","ic95_inf_s","ic95_sup_s","speedup"])
        for v,ts in leituras.items():
            media,dp = mean(ts),stdev(ts)
            margem = 2.032244509*dp/sqrt(35)
            ganho = mean(leituras["seq"])/media
            w.writerow([v,n,len(ts),media,dp,media-margem,media+margem,ganho])
            print(f"{v}: {media:.6f} s, IC 95% ± {margem:.6f} s, speedup {ganho:.3f}x")
    print("Resultados em",pasta)
