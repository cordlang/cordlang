"""Compare paired agent runs from metered turn.completed JSONL events."""
import argparse
import json
import math
import statistics
from pathlib import Path


def usage(file):
    total = dict(input_tokens=0, cached_input_tokens=0, output_tokens=0, turns=0)
    with file.open(encoding='utf-8') as stream:
        for line in stream:
            if not line.strip():
                continue
            event = json.loads(line)
            if event.get('type') != 'turn.completed':
                continue
            data = event['usage']
            counts = [data['input_tokens'], data.get('cached_input_tokens', 0), data['output_tokens']]
            if any(type(x) is not int or x < 0 for x in counts) or counts[1] > counts[0]:
                raise ValueError('Invalid token usage in ' + str(file))
            for k, v in zip(('input_tokens', 'cached_input_tokens', 'output_tokens'), counts):
                total[k] += v
            total['turns'] += 1
    if not total['turns']:
        raise ValueError('Missing measured turns in ' + str(file))
    return total


def compare(manifest):
    pairs = json.loads(manifest.read_text(encoding='utf-8'))
    if not pairs:
        raise ValueError('At least one pair is required')
    result = {}
    seen = set()
    by_target = {}
    for target in ['cord', 'react']:
        totals = {}
        by_target[target] = []
        passed = 0
        for pair in pairs:
            run = pair[target]
            if type(run['passed']) is not bool:
                raise ValueError('Use a Boolean test result')
            path = (manifest.parent / run['log']).resolve()
            if path in seen:
                raise ValueError('Duplicate log')
            seen.add(path)
            passed += run['passed']
            measured = usage(path)
            by_target[target].append(measured['input_tokens'] + measured['output_tokens'])
            for k, v in measured.items():
                totals[k] = totals.get(k, 0) + v
        tokens = totals['input_tokens'] + totals['output_tokens']
        result[target] = dict(**totals, runs=len(pairs), passed=passed,
                              uncached_input_tokens=totals['input_tokens']-totals['cached_input_tokens'],
                              total_tokens=tokens, success_rate=passed/len(pairs),
                              tokens_per_success=tokens/passed if passed else None)
    a, b = [result[k]['tokens_per_success'] for k in ['cord','react']]
    result['reduction_pct'] = round(100*(1-a/b), 2) if a and b else None
    # Matched successes only. The main estimate above still charges failed runs.
    deltas = sorted(100*(1-c/r) for pair,c,r in zip(pairs,by_target['cord'],by_target['react'])
                    if pair['cord']['passed'] and pair['react']['passed'] and r)
    result['matched_successes'] = len(deltas)
    if deltas:
        result['matched_reduction_pct'] = dict(
            median=statistics.median(deltas),
            p10=deltas[math.ceil(.10*len(deltas))-1],
            p90=deltas[math.ceil(.90*len(deltas))-1])
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('manifest', type=Path)
    print(json.dumps(compare(parser.parse_args().manifest), indent=2))
