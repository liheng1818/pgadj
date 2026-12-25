V={
'Person':('p','fn text,ln text,gender text,birthday bigint,ts bigint,ip text,browser text,speaks text,email text'),
'Post':('post','image text,ts bigint,ip text,browser text,lang text,content text,length int'),
'Comment':('comment64','ts bigint,ip text,browser text,content text,length int'),
'Forum':('forum','title text,ts bigint'),
'Place':('place','name text,url text,labels text'),
'Organisation':('org','labels text,name text,url text'),
'Tag':('tag','name text,url text'),
'TagClass':('tc','name text,url text')}
E={'Person_knows_Person':1,'Post_hasCreator_Person':2,'Comment_hasCreator_Person':2,'Comment_replyOf_Post':3,'Comment_replyOf_Comment':3,
'Person_isLocatedIn_Place':4,'Post_isLocatedIn_Place':4,'Comment_isLocatedIn_Place':4,'Forum_containerOf_Post':5,'Forum_hasModerator_Person':6,'Forum_hasMember_Person':7,
'Person_likes_Post':8,'Person_likes_Comment':8,'Post_hasTag_Tag':9,'Comment_hasTag_Tag':9,'Forum_hasTag_Tag':9,'Person_hasInterest_Tag':10,
'Person_studyAt_Organisation':11,'Person_workAt_Organisation':12,'Place_isPartOf_Place':13,'Organisation_isLocatedIn_Place':14,
'Tag_hasType_TagClass':15,'TagClass_isSubclassOf_TagClass':16}
