// Repeatable policy-only benchmark. Does not measure QTextDocument layout,
// GPU rendering, native frame timing, or actual command output throughput.
const {performance} = require('node:perf_hooks');
const {matches} = require('../components/ReaderPolicy.js');
const document = ('INFO: render tick; warning: missing sample; path=/tmp/project\n'.repeat(6000)).slice(0,262144);
const trials = 100;
function measure(label, text, query, sensitive) {
    for(let i=0;i<20;i++) matches(text,query,sensitive);
    const samples=[]; let result;
    for(let i=0;i<trials;i++) {
        const start=performance.now(); result=matches(text,query,sensitive); samples.push(performance.now()-start);
    }
    samples.sort((a,b)=>a-b);
    const percentile=p=>samples[Math.ceil(samples.length*p)-1].toFixed(3);
    console.log(`${label}: ${text.length} UTF-16 units; ${result.ranges.length}${result.limited?'+':''} matches; median=${percentile(.5)} ms p95=${percentile(.95)} ms p99=${percentile(.99)} ms`);
}
measure('ordinary search',document,'warning',false);
measure('no match',document,'not in document',false);
measure('dense capped search','x'.repeat(262144),'x',true);
