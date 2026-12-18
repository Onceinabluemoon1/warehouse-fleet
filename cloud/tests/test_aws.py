import boto3
import pytest
from moto import mock_aws

from fleetcloud.aws import DynamoTable, SqsQueue
from fleetcloud.ports import AllOf, AnyOf, ConditionFailed, Eq, Le, Lt, NotExists

pytestmark = pytest.mark.ready


@pytest.fixture
def aws(monkeypatch):
    for k in ("AWS_ACCESS_KEY_ID", "AWS_SECRET_ACCESS_KEY"): monkeypatch.setenv(k, "test")
    monkeypatch.setenv("AWS_DEFAULT_REGION", "us-west-2")
    with mock_aws(): yield


@pytest.fixture
def table(aws):
    db = boto3.resource("dynamodb")
    db.create_table(TableName="fleet", KeySchema=[{"AttributeName": "pk", "KeyType": "HASH"}], AttributeDefinitions=[{"AttributeName": "pk", "AttributeType": "S"}], BillingMode="PAY_PER_REQUEST")
    return DynamoTable(db.Table("fleet"))


@pytest.fixture
def queue(aws):
    sqs = boto3.client("sqs")
    return SqsQueue(sqs, sqs.create_queue(QueueName="telemetry")["QueueUrl"])


def test_dynamo_roundtrip_and_missing(table):
    assert table.get("k") is None
    table.put("k", {"holder": 7, "name": "a"})
    assert table.get("k") == {"holder": 7, "name": "a"}


def test_dynamo_put_if_absent(table):
    table.put("k", {"v": 1}, NotExists())
    with pytest.raises(ConditionFailed): table.put("k", {"v": 2}, NotExists())
    assert table.get("k") == {"v": 1}


def test_dynamo_attribute_conditions_match_the_fake(table):
    table.put("k", {"owner": "a", "n": 5})
    table.put("k", {"owner": "a", "n": 6}, Eq("owner", "a"))
    with pytest.raises(ConditionFailed): table.put("k", {"owner": "b", "n": 7}, Eq("owner", "b"))
    with pytest.raises(ConditionFailed): table.put("k", {"owner": "a", "n": 0}, Lt("n", 6))
    table.put("k", {"owner": "a", "n": 9}, Le("n", 6))
    table.put("k", {"owner": "c", "n": 1}, AnyOf((NotExists(), AllOf((Eq("owner", "a"), Lt("n", 10))))))
    assert table.get("k") == {"owner": "c", "n": 1}


def test_dynamo_condition_on_missing_item_fails(table):
    with pytest.raises(ConditionFailed): table.put("k", {"v": 1}, Eq("v", 1))
    with pytest.raises(ConditionFailed): table.delete("k", Eq("v", 1))


def test_dynamo_conditional_delete(table):
    table.put("k", {"owner": "a"})
    with pytest.raises(ConditionFailed): table.delete("k", Eq("owner", "b"))
    table.delete("k", Eq("owner", "a"))
    assert table.get("k") is None


def test_sqs_send_receive_delete(queue):
    queue.send("hello")
    msgs = queue.receive()
    assert [m.body for m in msgs] == ["hello"] and msgs[0].receive_count == 1
    queue.delete(msgs[0].receipt)
    assert queue.receive() == []
