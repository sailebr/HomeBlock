"""Evaluate a HomeBlock health CSV after physical burn-in. No fabricated samples."""
import argparse, csv, sys

def evaluate(rows, hours, max_failure_rate=0.01):
    if len(rows)<2:
        return False, ["Amostras insuficientes"]
    u=[int(r["uptime_s"]) for r in rows]
    duration=(u[-1]-u[0])/3600
    resets=sum(b<=a for a,b in zip(u,u[1:]))
    gaps=sum(b-a>420 for a,b in zip(u,u[1:]))
    offline=sum(int(r["wifi"])==0 for r in rows)
    heap=min(int(r["heap"]) for r in rows)
    queries=int(rows[-1]["total"])-int(rows[0]["total"])
    failures=int(rows[-1]["failures"])-int(rows[0]["failures"])
    rate=failures/max(queries,1)
    passed=duration>=hours and not resets and not gaps and not offline and heap>=30000 and queries>0 and 0<=rate<=max_failure_rate
    return passed,[f"Duracao: {duration:.2f} h / {hours} h",f"Reinicios: {resets}; lacunas: {gaps}; amostras sem Wi-Fi: {offline}",f"Heap minimo: {heap} B",f"Consultas: {queries}; falhas: {failures}; taxa: {rate:.2%}"]

def main():
    p=argparse.ArgumentParser();p.add_argument("csv");p.add_argument("--hours",type=int,choices=[24,48],default=24);a=p.parse_args()
    try:
        with open(a.csv,encoding="utf-8-sig",newline="") as f: ok,msg=evaluate(list(csv.DictReader(f)),a.hours)
    except (OSError,ValueError,KeyError) as e: print("CSV invalido:",e);return 2
    print("\n".join(msg));print("CRITERIOS AUTOMATIZADOS: "+("APROVADOS" if ok else "NAO APROVADOS"));return 0 if ok else 1
if __name__=="__main__":sys.exit(main())
