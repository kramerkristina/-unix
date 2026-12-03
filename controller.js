import { randomUUID } from 'node:crypto';
import { createServer } from 'node:http';
import { setTimeout as delay } from 'node:timers/promises';
import { Kafka, Partitioners } from 'kafkajs';

const partitions = 6;
const kafka = new Kafka({ clientId: 'controller', brokers: ['kafka:9092'] });
const admin = kafka.admin();
await admin.connect();
await admin.createTopics({ topics: [
  { topic: 'text-jobs', numPartitions: partitions },
  { topic: 'text-results', numPartitions: 1 },
] });
await admin.disconnect();

const producer = kafka.producer({ createPartitioner: Partitioners.DefaultPartitioner });
const consumer = kafka.consumer({ groupId: 'text-controller' });
const pending = new Map();
let nextPartition = 0;

await producer.connect();
await consumer.connect();
await consumer.subscribe({ topic: 'text-results', fromBeginning: true });
await consumer.run({
  eachMessage: async ({ message }) => {
    const batch = pending.get(message.key.toString());
    if (!batch) return;
    const result = JSON.parse(message.value);
    batch.results.set(result.index, result);
    if (batch.results.size === batch.size) {
      batch.resolve(Array.from({ length: batch.size }, (_, index) => batch.results.get(index)));
    }
  },
});

async function analyze(texts) {
  const key = randomUUID();
  const { promise, resolve } = Promise.withResolvers();
  pending.set(key, { results: new Map(), size: texts.length, resolve });
  const timer = new AbortController();
  try {
    const messages = texts.map((text, index) => {
      const partition = nextPartition;
      nextPartition = (nextPartition + 1) % partitions;
      return { key, partition, value: JSON.stringify({ index, text }) };
    });
    await producer.send({ topic: 'text-jobs', messages, timeout: 5000 });
    const results = await Promise.race([promise, delay(12000, null, { signal: timer.signal })]);
    if (!results) throw new Error('Workers timed out');
    return results;
  } finally {
    timer.abort();
    pending.delete(key);
  }
}

function reply(response, status, value) {
  response.writeHead(status, { 'Content-Type': 'application/json' });
  response.end(JSON.stringify(value));
}

const server = createServer({ requestTimeout: 5000, connectionsCheckingInterval: 1000 }, async (request, response) => {
  if (request.method !== 'POST' || request.url !== '/analyze') {
    return reply(response, 404, { error: 'Use POST /analyze' });
  }

  let texts;
  try {
    let body = '';
    for await (const chunk of request.setEncoding('utf8').iterator({ destroyOnReturn: false })) {
      body += chunk;
      if (body.length > 65536) {
        response.setHeader('Connection', 'close');
        return reply(response, 413, { error: 'Request too large' });
      }
    }
    ({ texts } = JSON.parse(body));
    if (!Array.isArray(texts) || texts.length < 1 || texts.length > 200 ||
        texts.some(text => typeof text !== 'string')) {
      throw new Error();
    }
  } catch {
    return reply(response, 400, { error: 'texts must be an array of 1–200 strings' });
  }

  try {
    reply(response, 200, { results: await analyze(texts) });
  } catch (error) {
    console.error(error.message);
    reply(response, 503, { error: 'Kafka or workers unavailable' });
  }
});

server.listen(8080, '0.0.0.0');
process.once('SIGTERM', () => {
  server.close(async () => {
    await consumer.disconnect();
    await producer.disconnect();
    console.log('Controller stopped');
  });
});
