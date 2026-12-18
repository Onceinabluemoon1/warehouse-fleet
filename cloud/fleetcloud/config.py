"""Environment-driven wiring. FLEET_ENDPOINT_URL points at LocalStack; unset it to use real AWS."""
import os

import boto3

from .aws import DynamoTable, SqsQueue

QUEUE, DLQ, TABLE = "fleet-telemetry", "fleet-telemetry-dlq", "fleet-state"


def _kw(): return {"endpoint_url": os.environ["FLEET_ENDPOINT_URL"]} if os.environ.get("FLEET_ENDPOINT_URL") else {}


def sqs(): return boto3.client("sqs", **_kw())


def dynamodb(): return boto3.resource("dynamodb", **_kw())


def queue(wait_seconds: int = 10) -> SqsQueue:
    c = sqs()
    return SqsQueue(c, c.get_queue_url(QueueName=QUEUE)["QueueUrl"], wait_seconds)


def table() -> DynamoTable: return DynamoTable(dynamodb().Table(TABLE))
