"""boto3 adapters for the Queue and Table ports. Point endpoint_url at LocalStack to run without an AWS account."""
from decimal import Decimal
from typing import Optional

from botocore.exceptions import ClientError

from .ports import AllOf, AnyOf, Condition, ConditionFailed, Eq, Le, Lt, Message, NotExists


class SqsQueue:
    def __init__(self, client, queue_url: str, wait_seconds: int = 0):
        self._c, self._url, self._wait = client, queue_url, wait_seconds

    def send(self, body):
        self._c.send_message(QueueUrl=self._url, MessageBody=body)

    def receive(self, max_messages=10):
        r = self._c.receive_message(QueueUrl=self._url, MaxNumberOfMessages=min(max_messages, 10), WaitTimeSeconds=self._wait, AttributeNames=["ApproximateReceiveCount"])
        return [Message(m["Body"], m["ReceiptHandle"], int(m.get("Attributes", {}).get("ApproximateReceiveCount", 1))) for m in r.get("Messages", [])]

    def delete(self, receipt):
        self._c.delete_message(QueueUrl=self._url, ReceiptHandle=receipt)


class _Expr:
    """Builds a DynamoDB ConditionExpression with placeholders for every name and value."""

    def __init__(self):
        self.names, self.values = {}, {}

    def build(self, cond: Condition) -> str:
        if isinstance(cond, NotExists): return "attribute_not_exists(pk)"
        if isinstance(cond, (AnyOf, AllOf)):
            joiner = " OR " if isinstance(cond, AnyOf) else " AND "
            return "(" + joiner.join(self.build(c) for c in cond.conds) + ")"
        n, v = f"#n{len(self.names)}", f":v{len(self.values)}"
        self.names[n], self.values[v] = cond.attr, cond.value
        op = {Eq: "=", Lt: "<", Le: "<="}[type(cond)]
        return f"{n} {op} {v}"


class DynamoTable:
    """One table, string partition key `pk`. Items are flat dicts of strings and integers."""

    def __init__(self, table):
        self._t = table

    def get(self, key):
        item = self._t.get_item(Key={"pk": key}, ConsistentRead=True).get("Item")
        if item is None: return None
        return {k: (int(v) if isinstance(v, Decimal) else v) for k, v in item.items() if k != "pk"}

    def _kwargs(self, condition: Optional[Condition]) -> dict:
        if condition is None: return {}
        e = _Expr()
        kw = {"ConditionExpression": e.build(condition)}
        if e.names: kw["ExpressionAttributeNames"] = e.names
        if e.values: kw["ExpressionAttributeValues"] = e.values
        return kw

    def _guard(self, key, call):
        try: call()
        except ClientError as err:
            if err.response["Error"]["Code"] == "ConditionalCheckFailedException": raise ConditionFailed(key) from None
            raise

    def put(self, key, item, condition=None):
        self._guard(key, lambda: self._t.put_item(Item={"pk": key, **item}, **self._kwargs(condition)))

    def delete(self, key, condition=None):
        self._guard(key, lambda: self._t.delete_item(Key={"pk": key}, **self._kwargs(condition)))
