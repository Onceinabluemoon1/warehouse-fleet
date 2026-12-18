"""Creates the queue (with a dead-letter queue) and the table. Safe to run more than once."""
import json

from . import config


def main():
    sqs, db = config.sqs(), config.dynamodb()
    dlq_url = sqs.create_queue(QueueName=config.DLQ)["QueueUrl"]
    dlq_arn = sqs.get_queue_attributes(QueueUrl=dlq_url, AttributeNames=["QueueArn"])["Attributes"]["QueueArn"]
    sqs.create_queue(QueueName=config.QUEUE, Attributes={"VisibilityTimeout": "30", "RedrivePolicy": json.dumps({"deadLetterTargetArn": dlq_arn, "maxReceiveCount": "5"})})
    if config.TABLE not in [t.name for t in db.tables.all()]:
        db.create_table(TableName=config.TABLE, KeySchema=[{"AttributeName": "pk", "KeyType": "HASH"}], AttributeDefinitions=[{"AttributeName": "pk", "AttributeType": "S"}], BillingMode="PAY_PER_REQUEST").wait_until_exists()
    print("ready:", config.QUEUE, config.DLQ, config.TABLE)


if __name__ == "__main__": main()
