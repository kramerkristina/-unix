import { hostname } from 'node:os';
import { Kafka, Partitioners } from 'kafkajs';

const worker = hostname();
const kafka = new Kafka({ clientId: worker, brokers: ['kafka:9092'] });
const consumer = kafka.consumer({ groupId: 'text-workers' });
const producer = kafka.producer({ createPartitioner: Partitioners.DefaultPartitioner });

await producer.connect();
await consumer.connect();
await consumer.subscribe({ topic: 'text-jobs', fromBeginning: true });
await consumer.run({
  eachMessage: async ({ message }) => {
    const { index, text } = JSON.parse(message.value);
    const result = {
      index,
      worker,
      words: (text.match(/\S+/gu) ?? []).length,
      characters: [...text].length,
      lines: text === '' ? 0 : text.split(/\r\n|\r|\n/u).length,
    };
    await producer.send({
      topic: 'text-results',
      messages: [{ key: message.key, value: JSON.stringify(result) }],
    });
  },
});

process.once('SIGTERM', async () => {
  await consumer.disconnect();
  await producer.disconnect();
  console.log(`${worker} stopped`);
});
