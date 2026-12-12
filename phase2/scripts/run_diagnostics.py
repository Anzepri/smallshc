#!/usr/bin/env python3
"""Repeat diagnostic experiments without touching the original results or input files.
Run from any directory: python3 phase2/scripts/run_diagnostics.py GROUP
"""
import argparse, csv, datetime, filecmp, json, os, re, shlex, shutil, statistics, subprocess, sys, time
from pathlib import Path

GROUPS = ('perf','strace','memory','valgrind','gdb','cpu','cache','boundary')
IO = ('unbuffered','buffered','mmap','sendfile')
PROC = ('fork','vfork','spawn')
EVENTS = ('task-clock','context-switches','cpu-migrations','page-faults','minor-faults','major-faults')
ROOT = Path(__file__).resolve().parents[2]
ENV = dict(os.environ, LC_ALL='C', DEBUGINFOD_URLS='')
for key in ('FILE_IO_LOG','PROCESS_LOG'):
    ENV.pop(key,None)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('group', choices=(*GROUPS,'all'))
    p.add_argument('--repeats', type=int, default=3, help='independent diagnostic repetitions / Hyperfine blocks (default 3)')
    p.add_argument('--runs', type=int, default=10, help='measured Hyperfine trials per block (default 10)')
    p.add_argument('--cpu', type=int, default=0)
    a = p.parse_args()
    if a.repeats < 3 or a.runs < 3: p.error('Use at least 3 repeats and 3 measured trials.')
    if a.cpu not in os.sched_getaffinity(0): p.error('Selected CPU is not in the allowed affinity list.')
    groups = GROUPS if a.group == 'all' else (a.group,)
    needed = {'taskset','vmtouch'}
    for g in groups:
        needed.update({'perf':{'perf','sudo'},'strace':{'strace'},'memory':set(),'valgrind':{'valgrind'},'gdb':{'gcc','gdb'},'cpu':{'hyperfine','stress-ng','mpstat'},'cache':{'hyperfine'},'boundary':{'hyperfine'}}[g])
    missing = [x for x in needed if not shutil.which(x)]
    if missing: p.error('Missing commands: '+', '.join(missing))
    for f in ('phase2/file_io','phase2/process_creation','phase2/testfiles/test1MB.dat','phase2/testfiles/test10MB.dat','phase2/testfiles/test100MB.dat'):
        if not (ROOT/f).is_file(): p.error('Missing '+f+'; run setup/build first.')
    for s in (1,10,100):
        if (ROOT/f'phase2/testfiles/test{s}MB.dat').stat().st_size != s*1024**2: p.error('Incorrect original test file size.')
    if 'perf' in groups:
        # Do not change perf_event_paranoid. Fail before collecting anything if sudo is unavailable.
        subprocess.run(['sudo','-v'],check=True)
    stamp = datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f')
    out = ROOT/'phase2/diagnostics/repeated'/stamp
    work = out/'workspace'; (work/'phase2/testfiles').mkdir(parents=True)
    for s in (1,10,100): shutil.copyfile(ROOT/f'phase2/testfiles/test{s}MB.dat',work/f'phase2/testfiles/test{s}MB.dat')
    for f in ('file_io','process_creation'): shutil.copy2(ROOT/'phase2'/f,work/'phase2'/f)
    (work/'phase2/output.dat').touch()  # preserves ordinary-user ownership even in sudo perf runs
    (work/'phase2/control1.dat').write_bytes((work/'phase2/testfiles/test1MB.dat').read_bytes())
    (out/'settings.json').write_text(json.dumps(dict(groups=groups,repeats=a.repeats,runs=a.runs,warmups=3,cpu=a.cpu,affinity=sorted(os.sched_getaffinity(0)),kernel=os.uname().release,started=stamp),indent=2))
    rows=[]; manifest=[]; summaries=[]
    def record(g,c,r,metric,value): rows.append((g,c,r,metric,value))
    def save():
        for name,header,data in [('measurements.csv',['group','condition','repeat','metric','value'],rows),('manifest.csv',['group','condition','repeat','exit_code','command'],manifest),('hyperfine_blocks.csv',['group','condition','block','n','mean_ms','stddev_ms','median_ms','min_ms','max_ms'],summaries)]:
            with (out/name).open('w',newline='') as f:
                w=csv.writer(f); w.writerow(header);w.writerows(data)
        grouped={}
        for g,c,r,m,v in rows: grouped.setdefault((g,c,m),[]).append(float(v))
        with (out/'summary.csv').open('w',newline='') as f:
            w=csv.writer(f);w.writerow(['group','condition','metric','n','mean','sample_sd','median','min','max'])
            for key,values in sorted(grouped.items()):
                w.writerow([*key,len(values),statistics.mean(values),statistics.stdev(values) if len(values)>1 else '',statistics.median(values),min(values),max(values)])
    def run(g,c,r,cmd,env=None,allow=(0,),cwd=work):
        d=out/g/c/f'repeat_{r:02d}';d.mkdir(parents=True,exist_ok=True)
        print(f'{g:9s} {c:26s} repeat {r}/{a.repeats}',flush=True)
        cp=subprocess.run(cmd,cwd=cwd,env=ENV if env is None else env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,errors='replace')
        (d/'stdout.txt').write_text(cp.stdout);(d/'stderr.txt').write_text(cp.stderr)
        manifest.append((g,c,r,cp.returncode,shlex.join(map(str,cmd))))
        if cp.returncode not in allow:
            raise RuntimeError(f'{g}/{c}/{r}: exit {cp.returncode}; see {d}')
        return cp,d
    def command(kind,m,s): return ['./phase2/'+('file_io' if kind=='io' else 'process_creation'),m,str(s)]
    def pin(cmd): return ['taskset','-c',str(a.cpu),*cmd]
    def warm(s): subprocess.run(['vmtouch','-t',f'phase2/testfiles/test{s}MB.dat'],cwd=work,env=ENV,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,check=True)
    def verify_copy(s):
        if not filecmp.cmp(work/f'phase2/testfiles/test{s}MB.dat',work/'phase2/output.dat',shallow=False): raise RuntimeError('Copied file failed byte comparison.')
    def internal(g,c,r,text):
        match=re.search(r'(?:Total execution time|Execution time):\s*([0-9.]+) ms',text)
        if match: record(g,c,r,'internal_ms',float(match.group(1)))
    def rotate(seq,r):
        n=(r-1)%len(seq);return seq[n:]+seq[:n]
    compare=[('io',m,100) for m in IO]+[('proc',m,100) for m in PROC]
    def diagnose(g):
        cases=compare if g in ('strace','perf') else ([('proc','fork',s) for s in (0,10,100)] if g=='memory' else [('io',m,1) for m in IO]+[('proc',m,100) for m in PROC])
        if g=='perf': cases=cases+[('proc',m,0) for m in PROC]
        for r in range(1,a.repeats+1):
            for kind,m,s in rotate(cases,r):
                c=f'{kind}_{m}_{s}';cmd=command(kind,m,s)
                if kind=='io': warm(s)
                if g=='strace':
                    cp,d=run(g,c,r,pin(['strace','-qq','-c',*(['-f'] if kind=='proc' else []),*cmd]))
                    # strace summary columns: percent, seconds, us/call, calls, optional errors, syscall
                    for line in cp.stderr.splitlines():
                        x=re.match(r'^\s*\d+(?:\.\d+)?\s+([\d.]+)\s+\d+\s+(\d+)\s+(?:(\d+)\s+)?(\w+)\s*$',line)
                        if x:
                            sec,calls,errs,name=x.groups(); record(g,c,r,'calls_'+name,int(calls));record(g,c,r,'errors_'+name,int(errs or 0));record(g,c,r,'syscall_cpu_ms_'+name,float(sec)*1000)
                    if not any(row[:4]==(g,c,r,'calls_total') for row in rows): raise RuntimeError('Missing strace total; inspect raw output.')
                elif g=='perf':
                    cp,d=run(g,c,r,['sudo','-n',*pin(['perf','stat','-x',';','--no-big-num','-e',','.join(EVENTS),'--',*cmd])])
                    seen=set()
                    for line in cp.stderr.splitlines():
                        fields=line.split(';')
                        if len(fields)>=3 and fields[2].strip() in EVENTS:
                            event=fields[2].strip(); value=float(fields[0].strip()); unit=fields[1].strip()
                            if event=='task-clock' and unit in ('sec','s'): value*=1000
                            record(g,c,r,event+('_ms' if event=='task-clock' else ''),value);seen.add(event)
                    if seen!=set(EVENTS): raise RuntimeError('Missing/unsupported perf counters; inspect stderr. No missing value is replaced by zero.')
                elif g=='memory':
                    cp,d=run(g,c,r,pin(['/usr/bin/time','-f','rss_kib=%M\nminor_faults=%R\nmajor_faults=%F\nvoluntary_switches=%w\ninvoluntary_switches=%c\nwall_seconds=%e',*cmd]))
                    for k,v in re.findall(r'^(\w+)=([\d.]+)$',cp.stderr,re.M): record(g,c,r,k,float(v))
                else:
                    cp,d=run(g,c,r,pin(['valgrind','--leak-check=full','--show-leak-kinds=all','--errors-for-leak-kinds=definite,possible','--error-exitcode=99','--trace-children=no','--track-fds=yes',*cmd]),allow=(0,99))
                    for metric,pat in [('heap_bytes_at_exit',r'in use at exit: ([\d,]+) bytes'),('memory_errors',r'ERROR SUMMARY: ([\d,]+) errors')]:
                        matches=re.findall(pat,cp.stderr)
                        if not matches: raise RuntimeError('Missing Memcheck summary; inspect stderr.')
                        record(g,c,r,metric,sum(int(v.replace(',','')) for v in matches))
                    record(g,c,r,'memcheck_exit_code',cp.returncode)
                internal(g,c,r,cp.stdout)
                if kind=='io': verify_copy(s)
            save()
    def gdb_check():
        src=ROOT/'phase2/process_creation.c'; lines=src.read_text().splitlines()
        line=next((i for i,l in enumerate(lines,1) if re.search(r'if\s*\(strcmp\(argv\[1\],\s*"fork"\)',l)),None)
        if not line: raise RuntimeError('Cannot locate post-allocation method dispatch in main; inspect source.')
        debug=work/'process_debug'
        subprocess.run(['gcc','-g','-O0','-Wall','-Wextra','-std=c11',str(src),'-o',str(debug)],check=True,env=ENV)
        for r in range(1,a.repeats+1):
            expressions=['set debuginfod enabled off','set disable-randomization off','set print inferior-events off',f'break {src}:{line}','run','printf "CHECK memory_size=%d bytes=%lu nonnull=%d first=%d second=%d\\n", memory_size, (unsigned long)bytes, memory != 0, memory[0], memory[4096]','continue']
            cmd=['gdb','-q','-batch']
            for e in expressions: cmd+=['-ex',e]
            cp,d=run('gdb','fork_100',r,cmd+['--args',str(debug),'fork','100'])
            match=re.search(r'CHECK memory_size=(\d+) bytes=(\d+) nonnull=(\d+) first=(\d+) second=(\d+)',cp.stdout)
            if not match: raise RuntimeError('GDB check missing. Inspect stdout/stderr.')
            vals=list(map(int,match.groups()))
            for k,v in zip(('memory_mib','bytes','nonnull','memory_0','memory_4096'),vals): record('gdb','fork_100',r,k,v)
            record('gdb','fork_100',r,'check_pass',int(vals==[100,104857600,1,1,1] and 'exited normally' in cp.stdout))
    def hf(g,c,r,cmd,prepare=None,log_internal=False,pinned=True):
        d=out/g/c/f'repeat_{r:02d}';d.mkdir(parents=True,exist_ok=True)
        args=['hyperfine','-N','--warmup','3','--runs',str(a.runs),'--export-csv',str(d/'hyperfine.csv'),'--export-json',str(d/'hyperfine.json')]
        env=ENV.copy()
        if log_internal:
            raw=d/'internal_raw.csv';raw.write_text('method,file,time_ms\n');env['FILE_IO_LOG']=str(raw)
        if prepare: args+=['--prepare',prepare]
        cp,_=run(g,c,r,(pin(args) if pinned else args)+[shlex.join(cmd)],env=env)
        with (d/'hyperfine.csv').open() as f: result=next(csv.DictReader(f))
        stats=[float(result[k])*1000 for k in ('mean','stddev','median','min','max')]
        summaries.append((g,c,r,a.runs,*stats))
        for k,v in zip(('block_mean_ms','block_sd_ms','block_median_ms','block_min_ms','block_max_ms'),stats): record(g,c,r,k,v)
        if log_internal:
            with raw.open() as f: values=list(csv.DictReader(f))
            if len(values)!=a.runs+3: raise RuntimeError('Unexpected internal trial count.')
            measured=[float(v['time_ms']) for v in values[3:]]
            with (d/'internal_measured.csv').open('w',newline='') as f:
                w=csv.writer(f);w.writerow(['trial','time_ms']);w.writerows(enumerate(measured,1))
            record(g,c,r,'internal_block_mean_ms',statistics.mean(measured));record(g,c,r,'internal_block_sd_ms',statistics.stdev(measured))
        print(f'  Hyperfine mean: {stats[0]:.3f} ms',flush=True)
    def cpu_tests():
        for r in range(1,a.repeats+1):
            for c in rotate(['baseline','affinity','loaded'],r):
                cmd=command('proc','fork',100)
                if c!='loaded': hf('cpu',c,r,cmd,pinned=(c!='baseline'));continue
                d=out/'cpu'/c/f'repeat_{r:02d}';d.mkdir(parents=True,exist_ok=True)
                with (d/'stress_ng.txt').open('w') as log:
                    stress=subprocess.Popen(pin(['stress-ng','--cpu','1','--timeout','180s','--metrics-brief']),cwd=work,env=ENV,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
                    try:
                        time.sleep(1)
                        if stress.poll() is not None: raise RuntimeError('stress-ng stopped before the benchmark.')
                        for position in ('before','after'):
                            if position=='after': hf('cpu',c,r,cmd)
                            with (d/f'mpstat_{position}.txt').open('w') as f: subprocess.run(['mpstat','-P','ALL','1','2'],env=ENV,stdout=f,stderr=subprocess.STDOUT,check=True)
                            if stress.poll() is not None: raise RuntimeError('stress-ng ended before load verification completed; repeat block.')
                        record('cpu',c,r,'stress_active_before_after',1)
                    finally:
                        if stress.poll() is None: stress.terminate()
                        try: stress.wait(timeout=10)
                        except subprocess.TimeoutExpired: stress.kill();stress.wait()
            save()
    def cache_tests():
        for r in range(1,a.repeats+1):
            for c in rotate(['warm','cold'],r):
                d=out/'cache'/c/f'repeat_{r:02d}';d.mkdir(parents=True,exist_ok=True)
                state=d/'cache_state.txt';state.write_text('')
                prep=work/'prepare_cache.sh'; flag='-t' if c=='warm' else '-e'; target='25600/25600' if c=='warm' else '0/25600'
                # No global cache drop, no sudo. Verify actual source page residency per invocation.
                if c == 'cold':
                    subprocess.run(['sync', '-d', 'phase2/testfiles/test100MB.dat'], cwd=work, check=True)
                prep.write_text(f'#!/bin/sh\nset -e\nvmtouch {flag} phase2/testfiles/test100MB.dat >/dev/null 2>&1\nstate=$(vmtouch phase2/testfiles/test100MB.dat 2>&1)\nprintf "%s\\n" "$state" >> {shlex.quote(str(state))}\nprintf "%s\\n" "$state" | grep -Eq "Resident Pages:[[:space:]]+{target}[[:space:]]"\n')
                prep.chmod(0o755)
                hf('cache',c,r,command('io','unbuffered',100),prepare='./prepare_cache.sh')
                checks=re.findall(r'Resident Pages:\s+(\d+/\d+)',state.read_text())
                if len(checks)!=a.runs+3 or any(x!=target for x in checks): raise RuntimeError('Unexpected cache residency or preparation count.')
                record('cache',c,r,'verified_preparations',len(checks));verify_copy(100)
            save()
    def boundary_tests():
        cases=[(size,m) for size in (1024,4096,65536,1048576,10485760,104857600) for m in ('unbuffered','mmap')]
        # Only replace a private alias. The C program reads actual size, not the number in its name.
        control=work/'phase2/testfiles/test100MB.dat'; alias=work/'phase2/testfiles/test1MB.dat'
        for r in range(1,a.repeats+1):
            for size,m in rotate(cases,r):
                with control.open('rb') as src,alias.open('wb') as dst:
                    remaining=size
                    while remaining:
                        chunk=src.read(min(remaining,1024*1024))
                        if not chunk: raise RuntimeError('Boundary source ended early.')
                        dst.write(chunk);remaining-=len(chunk)
                c=f'{m}_{size}B';hf('boundary',c,r,command('io',m,1),prepare='vmtouch -t phase2/testfiles/test1MB.dat',log_internal=True);verify_copy(1)
            save()
        shutil.copyfile(work/'phase2/control1.dat',alias)
    print('Results:',out,flush=True)
    try:
        for g in groups:
            if g in ('perf','strace','memory','valgrind'): diagnose(g)
            elif g=='gdb': gdb_check()
            elif g=='cpu': cpu_tests()
            elif g=='cache': cache_tests()
            elif g=='boundary': boundary_tests()
            save()
        print('Completed. Inspect manifest.csv, summary.csv, hyperfine_blocks.csv and raw logs.\n'+str(out),flush=True)
    finally:
        save()

if __name__=='__main__':
    try: main()
    except (RuntimeError,subprocess.CalledProcessError,ValueError,OSError) as e:
        print('Stopped:',e,file=sys.stderr);sys.exit(1)
